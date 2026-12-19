// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Camera/CameraModifier.h"
#include "Engine/Scene.h"
#include "Engine/TimerHandle.h"
#include "Components/SlateWrapperTypes.h"
#include "SaveKitSaveable.h"
#include "HorrorPhotoTypes.h"
#include "HorrorPhoneCameraComponent.generated.h"

class UHorrorCameraViewWidget;
class UHorrorPhoneComponent;
class UHorrorPhotoTargetComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class USoundBase;
class UTexture2D;
class UTextureRenderTarget2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHorrorPhotosChangedSignature);

/**
 *  The phone camera and its photos. Lives on the player controller ("PhoneCamera") and is saved with it (the photos).
 *
 *  Camera view: while the Camera app is open (phone UI up) and the phone has come close to the eyes, the view goes
 *  "through the phone": the arms and the phone are hidden from the player's view, a camera modifier adds the filter
 *  (cheap phone: grain, vignette, fringe, optional Filter Material; Night: brighter, green) and the zoom (FOV), and
 *  the full screen View Widget (WBP_CameraView) is shown, the HUD is hidden. Mouse look works (slower when zoomed).
 *  A scene capture renders the same view into a small render target only when it is needed: a few frames when the
 *  view comes up (warm-up) and a few frames after the shutter, then the shot is read (JPEG in the save) and the
 *  photo targets (UHorrorPhotoTargetComponent) in the frame are checked. The viewfinder itself is the player's view,
 *  so aiming costs nothing extra (Viewfinder Capture Interval / Horror.Phone.CaptureInterval keep it rendering).
 *  Modes: Photo, Flash (the phone LED flashes for the shot; noise "PhoneFlash" for the stalker), Night (drains the
 *  battery while the view is up).
 *  Photo targets with Visibility ThroughCamera / OnlyOnPhoto are hidden from the player's own view here.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorPhoneCameraComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UHorrorPhoneCameraComponent();

	/** The first local player's phone camera (on its controller), or null */
	static UHorrorPhoneCameraComponent* Get(const UObject* WorldContextObject);

	/** The Camera app asks for the camera view (it starts once the phone is close to the eyes) */
	void SetCameraWanted(bool bInWanted);

	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	bool IsInCameraView() const { return bInView; }

	/** Shutter. False when it can't take one now (no view, storage full, flash still busy, empty battery) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	bool TakePhoto();

	/** Steps the zoom (+1 = closer) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	void StepZoom(int32 Direction);

	/** Photo -> Flash -> Night (Direction +1) or back (-1) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	void CycleMode(int32 Direction);

	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	void SetCameraMode(EHorrorCameraMode NewMode);

	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	EHorrorCameraMode GetCameraMode() const { return CameraMode; }

	/** Magnification now (1 = none), smoothed */
	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	float GetZoom() const { return CurrentZoom; }

	/** Look speed multiplier while zoomed */
	float GetLookScale() const;

	// ---------- photos

	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	int32 GetPhotoCount() const { return Photos.Num(); }

	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	int32 GetMaxPhotos() const { return MaxPhotos; }

	/** Oldest first */
	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	const TArray<FHorrorPhoto>& GetPhotos() const { return Photos; }

	/** The picture of photo Index (decoded once and kept), or null */
	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	UTexture2D* GetPhotoTexture(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Phone|Camera")
	bool DeletePhoto(int32 Index);

	/** True when a kept photo shows this target (its Photo Tag) */
	UFUNCTION(BlueprintPure, Category = "Phone|Camera")
	bool HasPhotoOf(FGameplayTag PhotoTag) const;

	/** A photo was taken or deleted, or the photos were loaded */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Camera")
	FHorrorPhotosChangedSignature OnPhotosChanged;

	/** Hides / shows the photo targets' owners in the player's view (called by the targets) */
	void RefreshTargetVisibility();

	/** For the camera modifier: the filter of the current mode */
	void BuildPostProcess(FPostProcessSettings& OutSettings) const;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** Full screen camera UI (parent HorrorCameraViewWidget), shown while the camera view is up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	TSubclassOf<UHorrorCameraViewWidget> ViewWidgetClass;

	/** Optional post process material on top of the built-in filter (e.g. M_PhoneCameraFilter). Scalar "Night" = 0 / 1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Filter")
	TObjectPtr<UMaterialInterface> FilterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Filter", meta = (ClampMin = 0, ClampMax = 1))
	float FilmGrain = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Filter", meta = (ClampMin = 0, ClampMax = 1))
	float Vignette = 0.6f;

	/** Chromatic aberration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Filter", meta = (ClampMin = 0, ClampMax = 5))
	float Fringe = 1.5f;

	/** Colour saturation in Photo / Flash (1 = normal) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Filter", meta = (ClampMin = 0, ClampMax = 2))
	float Saturation = 0.8f;

	/** Night: brightness multiplier on the picture (colour gain on top of Night Tint) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Night", meta = (ClampMin = 1, ClampMax = 20))
	float NightGain = 4.0f;

	/** Night: extra exposure (f-stops). Keep 0: a bias moves the player's view out of Lumen's cached lighting
	 *  pre-exposure range (r.EyeAdaptation.CachedLightingPreExposure warning). Brighten with Night Gain instead */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Night", meta = (ClampMin = 0, ClampMax = 8))
	float NightExposureBias = 0.0f;

	/** Night: colour gain on a grey picture */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Night")
	FLinearColor NightTint = FLinearColor(0.55f, 1.25f, 0.6f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Night", meta = (ClampMin = 0, ClampMax = 1))
	float NightGrain = 0.7f;

	/** Night: battery percent per second while the view is up (on top of the LED) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Night", meta = (ClampMin = 0, Units = "Percent"))
	float NightBatteryDrain = 0.4f;

	/** Photos get Lumen global illumination and reflections like the player's view (scene captures have Lumen
	 *  off by default, so without it rooms lit by bounce light come out much darker or black) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photo")
	bool bPhotoLumen = true;

	/** Frames the capture renders after the shutter before the shot is read (its Lumen lighting, exposure and
	 *  anti-aliasing start from nothing and settle in them). More = closer to the viewfinder, a little later shot
	 *  (8 = about 0.13 s at 60 fps) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Performance", meta = (ClampMin = 1, ClampMax = 30))
	int32 PhotoWarmupFrames = 8;

	/** Frames the capture renders when the camera view comes up, so its shaders and buffers are ready before the
	 *  first shot (0 = none). The shot itself doesn't use their lighting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Performance", meta = (ClampMin = 0, ClampMax = 60))
	int32 ViewWarmupFrames = 2;

	/** While aiming: 0 = the capture renders only for the shot (cheapest); N = also every Nth frame, to keep its
	 *  lighting warm (1 = every frame, the old behaviour: the shot then keeps the running lighting). Console Horror.Phone.CaptureInterval overrides it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Performance", meta = (ClampMin = 0, ClampMax = 30))
	int32 ViewfinderCaptureInterval = 0;

	/** Saved photos only: brightness multiplier if they still differ from the viewfinder (1 = as captured; 1.3 matched the viewfinder in testing) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photo", meta = (ClampMin = 0.25, ClampMax = 4))
	float PhotoBrightness = 1.3f;

	/** Magnifications the zoom steps through (first = none) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom")
	TArray<float> ZoomLevels;

	/** Zoom change per second (magnification units) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Zoom", meta = (ClampMin = 0.1))
	float ZoomSpeed = 6.0f;

	/** LED brightness during the flash, times its normal intensity */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Flash", meta = (ClampMin = 1))
	float FlashIntensityScale = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Flash", meta = (ClampMin = 0.02, Units = "s"))
	float FlashTime = 0.12f;

	/** Battery percent per flash */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Flash", meta = (ClampMin = 0, Units = "Percent"))
	float FlashBatteryCost = 1.0f;

	/** The flash as a noise for the AI (0 = none): the stalker nearby notices it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Flash", meta = (ClampMin = 0, ClampMax = 1))
	float FlashNoiseLoudness = 0.35f;

	/** Photo size in pixels (16:9) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photos", meta = (ClampMin = 64, ClampMax = 1920))
	int32 PhotoWidth = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photos", meta = (ClampMin = 36, ClampMax = 1080))
	int32 PhotoHeight = 270;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photos", meta = (ClampMin = 10, ClampMax = 100))
	int32 JpegQuality = 85;

	/** Storage: no more photos past this (delete some in the Gallery) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Photos", meta = (ClampMin = 1, ClampMax = 200))
	int32 MaxPhotos = 30;

	/** How close to the eyes the phone must be (its close up blend) before the view switches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = 0, ClampMax = 1))
	float EnterViewAlpha = 0.9f;

	/** Seconds of the filter / zoom blend in and out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = 0, Units = "s"))
	float ViewBlendTime = 0.2f;

	/** 2D sounds (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Sounds")
	TObjectPtr<USoundBase> ShutterSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Sounds")
	TObjectPtr<USoundBase> ZoomSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Sounds")
	TObjectPtr<USoundBase> ModeSound;

	/** Storage full / no battery */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Sounds")
	TObjectPtr<USoundBase> ErrorSound;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** Saved, oldest first */
	UPROPERTY(SaveGame)
	TArray<FHorrorPhoto> Photos;

	/** Decoded pictures, by photo index (null = not decoded yet) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> PhotoTextures;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	UPROPERTY(Transient)
	TObjectPtr<UHorrorCameraViewWidget> ViewWidget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FilterInstance;

	UPROPERTY(Transient)
	TObjectPtr<class UHorrorPhoneCameraModifier> Modifier;

	/** Actors this component put into the controller's HiddenActors (targets, and the pawn / phone while in view) */
	TArray<TWeakObjectPtr<AActor>> HiddenTargets;
	TArray<TWeakObjectPtr<AActor>> HiddenForView;

	EHorrorCameraMode CameraMode = EHorrorCameraMode::Photo;
	int32 ZoomIndex = 0;
	float CurrentZoom = 1.0f;
	bool bWanted = false;
	bool bInView = false;

	/** HUD visibility before the view hid it */
	ESlateVisibility HUDVisibility = ESlateVisibility::SelfHitTestInvisible;
	bool bHUDHidden = false;

	/** The shot: capture frames left before it is read (0 = read it now, -1 = no shot in progress) */
	int32 ShotFramesLeft = -1;

	/** Warm-up captures left after the view came up; frames since the last interval capture */
	int32 ViewWarmupLeft = 0;
	int32 IntervalFramesWaited = 0;

	/** GFrameCounter of the last capture (a long gap = camera cut for the capture's history) */
	uint64 LastCaptureFrame = 0;

	/** Flash: the LED state to restore */
	float FlashSavedIntensity = 0.0f;
	bool bFlashLightWasOn = false;
	bool bFlashLightBoosted = false;
	FTimerHandle FlashTimer;

	UHorrorPhoneComponent* GetPhoneComponent() const;

	void EnterView();
	void ExitView();
	void UpdateCapture();

	/** Follows the camera and renders the capture once this frame */
	void CaptureFrame();

	/** Throws away the capture's view state: its Lumen scene, histories and exposure. They only update while it
	 *  renders, so after a pause they still hold the lighting of the last capture */
	void ResetCaptureState();

	/** The capture interval while aiming (console override, else Viewfinder Capture Interval) */
	int32 GetCaptureInterval() const;

	/** Reads the render target, stores the photo, checks the targets */
	void FinishPhoto();
	void EndFlash();

	/** The actors to hide from the player / the capture while in view: the pawn, what it carries, the phone */
	void GatherViewActors(TArray<AActor*>& OutActors) const;

	/** The enabled photo targets inside this view (frame, distance, line of sight) */
	void CaptureTargets(const FVector& ViewLocation, const FRotator& ViewRotation, float FOV, TArray<UHorrorPhotoTargetComponent*>& OutTargets) const;
	void NotifySettingsChanged() const;
	void PlayCameraSound(USoundBase* Sound) const;
};

/** The phone camera's filter and zoom on the player's camera (added by UHorrorPhoneCameraComponent) */
UCLASS()
class HORRORTEMPLATE_API UHorrorPhoneCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:

	UHorrorPhoneCameraModifier();

	void SetSource(UHorrorPhoneCameraComponent* InSource, float BlendTime);

protected:

	virtual void ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV, FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV) override;
	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

private:

	TWeakObjectPtr<UHorrorPhoneCameraComponent> Source;
};

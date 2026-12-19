// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneCameraComponent.h"
#include "HorrorCameraViewWidget.h"
#include "HorrorPhotoTargetComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhone.h"
#include "HorrorMainPlayerController.h"
#include "HorrorHUDWidget.h"
#include "HorrorSettings.h"
#include "HorrorNoise.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "CoreGlobals.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"
#include "HorrorTemplate.h"

#define LOCTEXT_NAMESPACE "HorrorPhoneCamera"

static TAutoConsoleVariable<int32> CVarHorrorPhoneCaptureInterval(
	TEXT("Horror.Phone.CaptureInterval"),
	-1,
	TEXT("Phone camera capture while aiming: -1 = the component's Viewfinder Capture Interval, 0 = only for the shot, N = every Nth frame (1 = every frame like before, for before / after measurements)"));

UHorrorPhoneCameraComponent::UHorrorPhoneCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	ZoomLevels = { 1.0f, 1.5f, 2.0f, 3.0f };
}

UHorrorPhoneCameraComponent* UHorrorPhoneCameraComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? PlayerController->FindComponentByClass<UHorrorPhoneCameraComponent>() : nullptr;
}

UHorrorPhoneComponent* UHorrorPhoneCameraComponent::GetPhoneComponent() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	return PlayerController ? PlayerController->GetPhone() : nullptr;
}

void UHorrorPhoneCameraComponent::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(ShutterSound, &UHorrorProjectSettings::CameraShutterSound);
	HorrorDefaultSounds::Fill(ZoomSound, &UHorrorProjectSettings::CameraZoomSound);
	HorrorDefaultSounds::Fill(ModeSound, &UHorrorProjectSettings::CameraModeSound);
	HorrorDefaultSounds::Fill(ErrorSound, &UHorrorProjectSettings::CameraErrorSound);

	PhotoTextures.SetNum(Photos.Num());

	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}

	// the photo: a small render target, rendered only for the shots (and a short warm-up when the view comes up)
	RenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("PhoneCameraTarget"));
	RenderTarget->RenderTargetFormat = RTF_RGBA8;
	RenderTarget->ClearColor = FLinearColor::Black;
	RenderTarget->InitAutoFormat(static_cast<uint32>(PhotoWidth), static_cast<uint32>(PhotoHeight));
	RenderTarget->UpdateResourceImmediate(true);

	Capture = NewObject<USceneCaptureComponent2D>(GetOwner(), TEXT("PhoneCameraCapture"));
	Capture->CaptureSource = SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->PostProcessBlendWeight = 1.0f;
	Capture->TextureTarget = RenderTarget;
	Capture->RegisterComponent();

	if (FilterMaterial)
	{
		FilterInstance = UMaterialInstanceDynamic::Create(FilterMaterial, this);
	}

	RefreshTargetVisibility();
}

void UHorrorPhoneCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bInView)
	{
		ExitView();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlashTimer);
	}

	if (Capture)
	{
		Capture->DestroyComponent();
		Capture = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UHorrorPhoneCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UHorrorPhoneComponent* Phone = GetPhoneComponent();
	const bool bPhoneUp = bWanted && Phone && Phone->IsUIOpen();

	if (!bInView && bPhoneUp && Phone->GetCloseUpAlpha() >= EnterViewAlpha)
	{
		EnterView();
	}
	else if (bInView && !bPhoneUp)
	{
		ExitView();
	}

	const float TargetZoom = bInView && ZoomLevels.IsValidIndex(ZoomIndex) ? FMath::Max(ZoomLevels[ZoomIndex], 1.0f) : 1.0f;
	CurrentZoom = FMath::FInterpConstantTo(CurrentZoom, TargetZoom, DeltaTime, ZoomSpeed);

	if (!bInView)
	{
		return;
	}

	// night vision eats the battery
	if (CameraMode == EHorrorCameraMode::Night && NightBatteryDrain > 0.0f && Phone)
	{
		Phone->SetBatteryLevel(Phone->GetBatteryLevel() - NightBatteryDrain * DeltaTime);
	}

	// the shot: the capture rendered its frames (the last one in an earlier frame, so it is on the GPU): read it
	if (ShotFramesLeft == 0)
	{
		ShotFramesLeft = -1;
		FinishPhoto();
		return;
	}

	if (ShotFramesLeft > 0)
	{
		--ShotFramesLeft;
		CaptureFrame();
		return;
	}

	if (ViewWarmupLeft > 0)
	{
		--ViewWarmupLeft;
		CaptureFrame();
		return;
	}

	const int32 CaptureInterval = GetCaptureInterval();
	if (CaptureInterval > 0 && ++IntervalFramesWaited >= CaptureInterval)
	{
		IntervalFramesWaited = 0;
		CaptureFrame();
	}
}

// ---------- view

void UHorrorPhoneCameraComponent::SetCameraWanted(bool bInWanted)
{
	bWanted = bInWanted;

	if (!bWanted)
	{
		if (bInView)
		{
			ExitView();
		}
		ZoomIndex = 0;
	}
}

void UHorrorPhoneCameraComponent::GatherViewActors(TArray<AActor*>& OutActors) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr)
	{
		OutActors.Add(Pawn);
		Pawn->GetAttachedActors(OutActors, false, true);
	}

	const UHorrorPhoneComponent* Phone = GetPhoneComponent();
	if (AHorrorPhone* PhoneActor = Phone ? Phone->GetPhone() : nullptr)
	{
		OutActors.AddUnique(PhoneActor);
	}
}

void UHorrorPhoneCameraComponent::EnterView()
{
	AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	if (!PlayerController || !PlayerController->IsLocalController() || !Capture)
	{
		return;
	}

	bInView = true;
	ZoomIndex = 0;

	// the arms, what they hold and the phone leave the player's view and the photo (lights keep shining)
	TArray<AActor*> ViewActors;
	GatherViewActors(ViewActors);

	HiddenForView.Reset();
	Capture->HiddenActors.Reset();
	for (AActor* Actor : ViewActors)
	{
		if (!PlayerController->HiddenActors.Contains(Actor))
		{
			PlayerController->HiddenActors.Add(Actor);
			HiddenForView.Add(Actor);
		}
		Capture->HiddenActors.Add(Actor);
	}

	RefreshTargetVisibility();

	// filter and zoom on the player's camera
	if (APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager)
	{
		Modifier = Cast<UHorrorPhoneCameraModifier>(CameraManager->FindCameraModifierByClass(UHorrorPhoneCameraModifier::StaticClass()));
		if (!Modifier)
		{
			Modifier = Cast<UHorrorPhoneCameraModifier>(CameraManager->AddNewCameraModifier(UHorrorPhoneCameraModifier::StaticClass()));
		}

		if (Modifier)
		{
			Modifier->SetSource(this, ViewBlendTime);
			Modifier->EnableModifier();
		}
	}

	// the capture renders only when needed: a short warm-up now (its Lumen lighting and exposure), then for the shots
	Capture->bCaptureEveryFrame = false;
	ViewWarmupLeft = ViewWarmupFrames;
	IntervalFramesWaited = 0;
	UpdateCapture();

	// the HUD gives way to the camera UI
	if (UHorrorHUDWidget* HUD = PlayerController->GetHUDWidget())
	{
		HUDVisibility = HUD->GetVisibility();
		HUD->SetVisibility(ESlateVisibility::Hidden);
		bHUDHidden = true;
	}

	if (!ViewWidget && ViewWidgetClass)
	{
		ViewWidget = CreateWidget<UHorrorCameraViewWidget>(PlayerController, ViewWidgetClass);
	}

	if (ViewWidget)
	{
		ViewWidget->SetCameraComponent(this);
		if (!ViewWidget->IsInViewport())
		{
			ViewWidget->AddToViewport(20);
		}
		ViewWidget->ViewShown();
	}

	NotifySettingsChanged();
}

void UHorrorPhoneCameraComponent::ExitView()
{
	bInView = false;
	ZoomIndex = 0;

	// a shot in progress: dropped, the LED goes back
	ShotFramesLeft = -1;
	ViewWarmupLeft = 0;
	EndFlash();

	if (Capture)
	{
		Capture->bCaptureEveryFrame = false;
	}

	if (Modifier)
	{
		Modifier->DisableModifier(false);
	}

	AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	if (PlayerController)
	{
		for (const TWeakObjectPtr<AActor>& Hidden : HiddenForView)
		{
			if (AActor* Actor = Hidden.Get())
			{
				PlayerController->HiddenActors.Remove(Actor);
			}
		}

		if (bHUDHidden)
		{
			if (UHorrorHUDWidget* HUD = PlayerController->GetHUDWidget())
			{
				HUD->SetVisibility(HUDVisibility);
			}
		}
	}
	HiddenForView.Reset();
	bHUDHidden = false;

	if (ViewWidget && ViewWidget->IsInViewport())
	{
		ViewWidget->RemoveFromParent();
	}

	RefreshTargetVisibility();
}

void UHorrorPhoneCameraComponent::UpdateCapture()
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	const APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	if (!Capture || !CameraManager)
	{
		return;
	}

	Capture->SetWorldLocationAndRotation(CameraManager->GetCameraLocation(), CameraManager->GetCameraRotation());
	Capture->FOVAngle = CameraManager->GetFOVAngle();
	Capture->PostProcessSettings = FPostProcessSettings();
	BuildPostProcess(Capture->PostProcessSettings);

	// scene captures turn Lumen off by default (SetupViewFamilyForSceneCapture): give it back so the photo is lit
	// like the viewfinder (needs the capture's view state: bAlwaysPersistRenderingState)
	if (bPhotoLumen)
	{
		FPostProcessSettings& CaptureSettings = Capture->PostProcessSettings;
		CaptureSettings.bOverride_DynamicGlobalIlluminationMethod = true;
		CaptureSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
		CaptureSettings.bOverride_ReflectionMethod = true;
		CaptureSettings.ReflectionMethod = EReflectionMethod::Lumen;

		// a shot has only a few frames to light its own Lumen scene: update as much of it per frame as the engine allows
		CaptureSettings.bOverride_LumenSceneLightingUpdateSpeed = true;
		CaptureSettings.LumenSceneLightingUpdateSpeed = 16.0f;
		CaptureSettings.bOverride_LumenFinalGatherLightingUpdateSpeed = true;
		CaptureSettings.LumenFinalGatherLightingUpdateSpeed = 4.0f;
	}

	// and the exposure follows that lighting at once (the first frame, before any bounce light, would set it too high)
	constexpr float InstantExposureSpeed = 100.0f;
	Capture->PostProcessSettings.bOverride_AutoExposureSpeedUp = true;
	Capture->PostProcessSettings.AutoExposureSpeedUp = InstantExposureSpeed;
	Capture->PostProcessSettings.bOverride_AutoExposureSpeedDown = true;
	Capture->PostProcessSettings.AutoExposureSpeedDown = InstantExposureSpeed;
}

void UHorrorPhoneCameraComponent::ResetCaptureState()
{
	if (!Capture)
	{
		return;
	}

	// GetViewState releases the state while it isn't persistent; the next capture allocates a new one
	Capture->bAlwaysPersistRenderingState = false;
	Capture->GetViewState(0);
	Capture->bAlwaysPersistRenderingState = true;

	// the next capture is a camera cut
	LastCaptureFrame = 0;
}

void UHorrorPhoneCameraComponent::CaptureFrame()
{
	if (!Capture)
	{
		return;
	}

	UpdateCapture();

	// after a pause the capture's history (anti-aliasing, Lumen, exposure) belongs to an old view: start it fresh.
	// A camera cut also sets the capture's auto exposure straight to its target
	constexpr uint64 StaleHistoryFrames = 10;
	if (GFrameCounter - LastCaptureFrame > StaleHistoryFrames)
	{
		Capture->bCameraCutThisFrame = true;
	}
	LastCaptureFrame = GFrameCounter;

	// rendered with this frame (before the main view)
	Capture->CaptureSceneDeferred();
}

int32 UHorrorPhoneCameraComponent::GetCaptureInterval() const
{
	const int32 ConsoleInterval = CVarHorrorPhoneCaptureInterval.GetValueOnGameThread();
	return ConsoleInterval >= 0 ? ConsoleInterval : ViewfinderCaptureInterval;
}

void UHorrorPhoneCameraComponent::BuildPostProcess(FPostProcessSettings& OutSettings) const
{
	const bool bNight = CameraMode == EHorrorCameraMode::Night;

	OutSettings.bOverride_FilmGrainIntensity = true;
	OutSettings.FilmGrainIntensity = bNight ? NightGrain : FilmGrain;

	OutSettings.bOverride_VignetteIntensity = true;
	OutSettings.VignetteIntensity = Vignette;

	OutSettings.bOverride_SceneFringeIntensity = true;
	OutSettings.SceneFringeIntensity = Fringe;

	const float ColorAmount = bNight ? 0.0f : Saturation;
	OutSettings.bOverride_ColorSaturation = true;
	OutSettings.ColorSaturation = FVector4(ColorAmount, ColorAmount, ColorAmount, 1.0f);

	if (bNight)
	{
		OutSettings.bOverride_ColorGain = true;
		OutSettings.ColorGain = FVector4(NightTint.R * NightGain, NightTint.G * NightGain, NightTint.B * NightGain, 1.0f);

		if (NightExposureBias > 0.0f)
		{
			OutSettings.bOverride_AutoExposureBias = true;
			OutSettings.AutoExposureBias = NightExposureBias;
		}
	}

	if (FilterInstance)
	{
		FilterInstance->SetScalarParameterValue(TEXT("Night"), bNight ? 1.0f : 0.0f);
		OutSettings.AddBlendable(FilterInstance.Get(), 1.0f);
	}
}

float UHorrorPhoneCameraComponent::GetLookScale() const
{
	return bInView ? 1.0f / FMath::Max(CurrentZoom, 1.0f) : 1.0f;
}

// ---------- settings

void UHorrorPhoneCameraComponent::StepZoom(int32 Direction)
{
	if (ZoomLevels.IsEmpty() || Direction == 0)
	{
		return;
	}

	const int32 NewIndex = FMath::Clamp(ZoomIndex + FMath::Sign(Direction), 0, ZoomLevels.Num() - 1);
	if (NewIndex != ZoomIndex)
	{
		ZoomIndex = NewIndex;
		PlayCameraSound(ZoomSound);
		NotifySettingsChanged();
	}
}

void UHorrorPhoneCameraComponent::CycleMode(int32 Direction)
{
	if (Direction == 0)
	{
		return;
	}

	constexpr int32 ModeCount = 3;
	const int32 NewMode = (static_cast<int32>(CameraMode) + FMath::Sign(Direction) + ModeCount) % ModeCount;
	SetCameraMode(static_cast<EHorrorCameraMode>(NewMode));
}

void UHorrorPhoneCameraComponent::SetCameraMode(EHorrorCameraMode NewMode)
{
	if (CameraMode == NewMode)
	{
		return;
	}

	CameraMode = NewMode;
	PlayCameraSound(ModeSound);
	NotifySettingsChanged();
}

void UHorrorPhoneCameraComponent::NotifySettingsChanged() const
{
	if (ViewWidget && bInView)
	{
		const float TargetZoom = ZoomLevels.IsValidIndex(ZoomIndex) ? ZoomLevels[ZoomIndex] : 1.0f;
		ViewWidget->SettingsChanged(CameraMode, TargetZoom);
	}
}

void UHorrorPhoneCameraComponent::PlayCameraSound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

// ---------- photos

bool UHorrorPhoneCameraComponent::TakePhoto()
{
	if (!bInView || ShotFramesLeft >= 0 || bFlashLightBoosted)
	{
		return false;
	}

	UHorrorPhoneComponent* Phone = GetPhoneComponent();
	if (!Phone || Phone->GetBatteryLevel() <= 0.0f)
	{
		PlayCameraSound(ErrorSound);
		if (ViewWidget)
		{
			ViewWidget->PhotoFailed(LOCTEXT("BatteryEmpty", "Battery empty"));
		}
		return false;
	}

	if (Photos.Num() >= MaxPhotos)
	{
		PlayCameraSound(ErrorSound);
		if (ViewWidget)
		{
			ViewWidget->PhotoFailed(LOCTEXT("StorageFull", "Storage full"));
		}
		return false;
	}

	PlayCameraSound(ShutterSound);

	// the capture paused while aiming: a light switched since then would still be lit (or dark) in the photo
	if (GetCaptureInterval() != 1)
	{
		ResetCaptureState();
	}

	// flash: the LED much brighter for a moment; the shot is read once the lit frames were captured
	if (CameraMode == EHorrorCameraMode::Flash)
	{
		AHorrorPhone* PhoneActor = Phone->GetPhone();
		UPointLightComponent* Light = PhoneActor ? PhoneActor->GetLightComponent() : nullptr;
		if (Light)
		{
			bFlashLightWasOn = PhoneActor->IsOn();
			FlashSavedIntensity = Light->Intensity;
			Light->SetIntensity(FlashSavedIntensity * FlashIntensityScale);
			if (!bFlashLightWasOn)
			{
				PhoneActor->TurnOn();
			}
			bFlashLightBoosted = true;

			Phone->SetBatteryLevel(Phone->GetBatteryLevel() - FlashBatteryCost);

			if (FlashNoiseLoudness > 0.0f)
			{
				const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
				if (APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr)
				{
					UHorrorNoiseLibrary::ReportNoise(this, Pawn->GetActorLocation(), FlashNoiseLoudness, Pawn, TEXT("PhoneFlash"));
				}
			}

			ShotFramesLeft = FMath::Max(PhotoWarmupFrames, 2);
			GetWorld()->GetTimerManager().SetTimer(FlashTimer, this, &UHorrorPhoneCameraComponent::EndFlash, FlashTime, false);
			return true;
		}
	}

	// the capture renders a few frames from now on, then Tick reads the shot
	ShotFramesLeft = FMath::Max(PhotoWarmupFrames, 1);
	return true;
}

void UHorrorPhoneCameraComponent::EndFlash()
{
	if (!bFlashLightBoosted)
	{
		return;
	}

	// the lit frames are not read yet (a low frame rate): keep the light a little longer
	if (ShotFramesLeft >= 0)
	{
		GetWorld()->GetTimerManager().SetTimer(FlashTimer, this, &UHorrorPhoneCameraComponent::EndFlash, 0.03f, false);
		return;
	}

	bFlashLightBoosted = false;

	const UHorrorPhoneComponent* Phone = GetPhoneComponent();
	AHorrorPhone* PhoneActor = Phone ? Phone->GetPhone() : nullptr;
	if (UPointLightComponent* Light = PhoneActor ? PhoneActor->GetLightComponent() : nullptr)
	{
		Light->SetIntensity(FlashSavedIntensity);
		if (!bFlashLightWasOn)
		{
			PhoneActor->TurnOff();
		}
	}
}

void UHorrorPhoneCameraComponent::FinishPhoto()
{
	FTextureRenderTargetResource* Resource = RenderTarget ? RenderTarget->GameThread_GetRenderTargetResource() : nullptr;
	const int32 SizeX = RenderTarget ? static_cast<int32>(RenderTarget->SizeX) : 0;
	const int32 SizeY = RenderTarget ? static_cast<int32>(RenderTarget->SizeY) : 0;

	TArray<FColor> Pixels;
	if (!Resource || !static_cast<FRenderTarget*>(Resource)->ReadPixels(Pixels) || Pixels.Num() != SizeX * SizeY || SizeX <= 0)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Phone camera: the photo could not be read."));
		return;
	}

	// the capture leaves alpha undefined: the photo is opaque; Photo Brightness scales in linear space
	const bool bScaleBrightness = !FMath::IsNearlyEqual(PhotoBrightness, 1.0f);
	for (FColor& Pixel : Pixels)
	{
		if (bScaleBrightness)
		{
			FLinearColor Linear = FLinearColor::FromSRGBColor(Pixel);
			Linear.R *= PhotoBrightness;
			Linear.G *= PhotoBrightness;
			Linear.B *= PhotoBrightness;
			Pixel = Linear.ToFColorSRGB();
		}
		Pixel.A = 255;
	}

	const FImageView Image(Pixels.GetData(), SizeX, SizeY, EGammaSpace::sRGB);
	TArray64<uint8> Jpeg;
	if (!FImageUtils::CompressImage(Jpeg, TEXT("jpg"), Image, JpegQuality))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Phone camera: JPEG compression failed."));
		return;
	}

	FHorrorPhoto Photo;
	Photo.ImageData.Append(Jpeg.GetData(), static_cast<int32>(Jpeg.Num()));
	Photo.Mode = CameraMode;
	if (const UHorrorPhoneComponent* Phone = GetPhoneComponent())
	{
		Photo.Time = Phone->GetClockText();
	}

	// what is in the shot (the capture's view: the same as the player's)
	TArray<UHorrorPhotoTargetComponent*> Captured;
	if (Capture)
	{
		CaptureTargets(Capture->GetComponentLocation(), Capture->GetComponentRotation(), Capture->FOVAngle, Captured);
	}
	for (const UHorrorPhotoTargetComponent* Target : Captured)
	{
		if (Target->PhotoTag.IsValid())
		{
			Photo.Subjects.AddTag(Target->PhotoTag);
		}
	}

	Photos.Add(MoveTemp(Photo));
	PhotoTextures.SetNum(Photos.Num());
	UTexture2D* Texture = FImageUtils::ImportBufferAsTexture2D(Photos.Last().ImageData);
	PhotoTextures.Last() = Texture;

	for (UHorrorPhotoTargetComponent* Target : Captured)
	{
		if (IsValid(Target))
		{
			Target->NotifyPhotographed();
		}
	}

	if (ViewWidget)
	{
		ViewWidget->PhotoTaken(Texture, Photos.Num(), MaxPhotos);
	}

	OnPhotosChanged.Broadcast();
}

void UHorrorPhoneCameraComponent::CaptureTargets(const FVector& ViewLocation, const FRotator& ViewRotation, float FOV, TArray<UHorrorPhotoTargetComponent*>& OutTargets) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double HalfTan = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FOV, 1.0f, 170.0f) * 0.5));
	const double Aspect = PhotoHeight > 0 ? static_cast<double>(PhotoWidth) / PhotoHeight : 16.0 / 9.0;

	TArray<AActor*> ViewActors;
	GatherViewActors(ViewActors);

	for (TObjectIterator<UHorrorPhotoTargetComponent> It; It; ++It)
	{
		UHorrorPhotoTargetComponent* Target = *It;
		if (!IsValid(Target) || Target->GetWorld() != World || !Target->IsRegistered() || !Target->bTargetEnabled)
		{
			continue;
		}

		const FVector Point = Target->GetComponentLocation();
		const FVector Local = ViewRotation.UnrotateVector(Point - ViewLocation);
		if (Local.X <= 1.0 || Local.Size() > Target->MaxDistance)
		{
			continue;
		}

		const double Limit = 1.0 - FMath::Clamp(Target->FrameMargin, 0.0f, 0.9f);
		const double ScreenX = Local.Y / (Local.X * HalfTan);
		const double ScreenY = Local.Z / (Local.X * HalfTan / Aspect);
		if (FMath::Abs(ScreenX) > Limit || FMath::Abs(ScreenY) > Limit)
		{
			continue;
		}

		if (Target->bRequireLineOfSight)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(PhonePhoto), true);
			Params.AddIgnoredActors(ViewActors);
			Params.AddIgnoredActor(Target->GetOwner());

			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, ViewLocation, Point, ECC_Visibility, Params))
			{
				continue;
			}
		}

		OutTargets.Add(Target);
	}
}

UTexture2D* UHorrorPhoneCameraComponent::GetPhotoTexture(int32 Index)
{
	if (!Photos.IsValidIndex(Index))
	{
		return nullptr;
	}

	PhotoTextures.SetNum(Photos.Num());
	if (!PhotoTextures[Index] && !Photos[Index].ImageData.IsEmpty())
	{
		PhotoTextures[Index] = FImageUtils::ImportBufferAsTexture2D(Photos[Index].ImageData);
	}
	return PhotoTextures[Index];
}

bool UHorrorPhoneCameraComponent::DeletePhoto(int32 Index)
{
	if (!Photos.IsValidIndex(Index))
	{
		return false;
	}

	Photos.RemoveAt(Index);
	if (PhotoTextures.IsValidIndex(Index))
	{
		PhotoTextures.RemoveAt(Index);
	}
	PhotoTextures.SetNum(Photos.Num());

	OnPhotosChanged.Broadcast();
	return true;
}

bool UHorrorPhoneCameraComponent::HasPhotoOf(FGameplayTag PhotoTag) const
{
	return PhotoTag.IsValid() && Photos.ContainsByPredicate([&PhotoTag](const FHorrorPhoto& Photo) { return Photo.Subjects.HasTagExact(PhotoTag); });
}

void UHorrorPhoneCameraComponent::OnSaveDataLoaded_Implementation()
{
	// decoded again on demand
	PhotoTextures.Reset();
	PhotoTextures.SetNum(Photos.Num());

	OnPhotosChanged.Broadcast();
}

// ---------- photo targets

void UHorrorPhoneCameraComponent::RefreshTargetVisibility()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	const UWorld* World = GetWorld();
	if (!PlayerController || !PlayerController->IsLocalController() || !World)
	{
		return;
	}

	for (const TWeakObjectPtr<AActor>& Hidden : HiddenTargets)
	{
		if (AActor* Actor = Hidden.Get())
		{
			PlayerController->HiddenActors.Remove(Actor);
		}
	}
	HiddenTargets.Reset();

	for (TObjectIterator<UHorrorPhotoTargetComponent> It; It; ++It)
	{
		const UHorrorPhotoTargetComponent* Target = *It;
		AActor* TargetOwner = IsValid(Target) && Target->GetWorld() == World && Target->HasBegunPlay() ? Target->GetOwner() : nullptr;
		if (!IsValid(TargetOwner))
		{
			continue;
		}

		const bool bHide = Target->Visibility == EHorrorPhotoVisibility::OnlyOnPhoto
			|| (Target->Visibility == EHorrorPhotoVisibility::ThroughCamera && !bInView);

		if (bHide && !PlayerController->HiddenActors.Contains(TargetOwner))
		{
			PlayerController->HiddenActors.Add(TargetOwner);
			HiddenTargets.Add(TargetOwner);
		}
	}
}

// ---------- camera modifier

UHorrorPhoneCameraModifier::UHorrorPhoneCameraModifier()
{
	AlphaInTime = 0.2f;
	AlphaOutTime = 0.2f;
}

void UHorrorPhoneCameraModifier::SetSource(UHorrorPhoneCameraComponent* InSource, float BlendTime)
{
	Source = InSource;
	AlphaInTime = BlendTime;
	AlphaOutTime = BlendTime;
}

void UHorrorPhoneCameraModifier::ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV, FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV)
{
	// the out location / rotation are the in ones (same struct): only the FOV changes
	const UHorrorPhoneCameraComponent* PhoneCamera = Source.Get();
	const float Zoom = PhoneCamera ? FMath::Lerp(1.0f, FMath::Max(PhoneCamera->GetZoom(), 1.0f), Alpha) : 1.0f;

	// real magnification: the tangent of the half angle shrinks by Zoom
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(FOV * 0.5f)) / Zoom;
	NewFOV = FMath::RadiansToDegrees(2.0f * FMath::Atan(HalfTan));
}

void UHorrorPhoneCameraModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	if (const UHorrorPhoneCameraComponent* PhoneCamera = Source.Get())
	{
		PhoneCamera->BuildPostProcess(PostProcessSettings);
		PostProcessBlendWeight = Alpha;
	}
}

#undef LOCTEXT_NAMESPACE

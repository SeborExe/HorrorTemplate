// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FocusZoomComponent.generated.h"

class UCameraComponent;

/**
 *  "Take a closer look": while held (Q), the camera narrows its field of view a little, then eases back.
 *  Not binoculars - the default ZoomFOVScale 0.85 is about 1.25× magnification. The arms' First Person
 *  FOV zooms by the same factor (bZoomArms), so the arms and the item held in the hand (which renders with
 *  the world FOV) stay together. Look speed slows down with the zoom so aiming feels the same.
 *
 *  Ticks only while the zoom changes. Lives on the player pawn.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UFocusZoomComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UFocusZoomComponent();

	/** Zoom in (true) or back out (false) */
	UFUNCTION(BlueprintCallable, Category = "Focus Zoom")
	void SetZooming(bool bZoom);

	UFUNCTION(BlueprintPure, Category = "Focus Zoom")
	bool IsZooming() const { return bWantsZoom; }

	/** 0 normal .. 1 fully zoomed */
	UFUNCTION(BlueprintPure, Category = "Focus Zoom")
	float GetZoomAlpha() const { return ZoomAlpha; }

	/** Multiplier for look input at the current zoom (1 when not zoomed) */
	UFUNCTION(BlueprintPure, Category = "Focus Zoom")
	float GetLookScale() const;

	/**
	 *  Zoom another camera, e.g. a hiding spot's while hidden. Null = back to the pawn's camera. The previous
	 *  camera gets its normal FOV back
	 */
	UFUNCTION(BlueprintCallable, Category = "Focus Zoom")
	void SetZoomCamera(UCameraComponent* NewCamera);

	/** Field of view when not zoomed (e.g. from an FOV setting). Defaults to the camera's FOV at BeginPlay */
	UFUNCTION(BlueprintCallable, Category = "Focus Zoom")
	void SetBaseFieldOfView(float NewFOV);

protected:

	/** Zoomed FOV = normal FOV × this. 0.85 ≈ 1.25× closer; lower = stronger */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Zoom", meta = (ClampMin = 0.3, ClampMax = 1))
	float ZoomFOVScale = 0.85f;

	/** How fast the zoom eases in / out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Zoom", meta = (ClampMin = 0.1))
	float ZoomInSpeed = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Zoom", meta = (ClampMin = 0.1))
	float ZoomOutSpeed = 9.0f;

	/**
	 *  Zoom the arms' First Person Field Of View too. Keep it on: held items render with the world FOV,
	 *  so zooming only the world makes them drift away from the hand
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Zoom")
	bool bZoomArms = true;

	/** Slow the look speed down with the zoom (by the FOV ratio) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Zoom")
	bool bScaleLookWithZoom = true;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	void ApplyFOV();

	/** The camera being zoomed */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	/** The pawn's own camera */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> OwnCamera;

	/** Camera's FOVs when it was taken over */
	void CaptureBaseFOV();

	float BaseFOV = 90.0f;
	float BaseFirstPersonFOV = 70.0f;
	float ZoomAlpha = 0.0f;
	bool bWantsZoom = false;
};

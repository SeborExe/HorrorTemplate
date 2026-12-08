// Copyright Epic Games, Inc. All Rights Reserved.

#include "FocusZoomComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Actor.h"

UFocusZoomComponent::UFocusZoomComponent()
{
	// ticks only while easing in / out
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UFocusZoomComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnCamera = GetOwner() ? GetOwner()->FindComponentByClass<UCameraComponent>() : nullptr;
	Camera = OwnCamera;
	CaptureBaseFOV();
}

void UFocusZoomComponent::CaptureBaseFOV()
{
	if (Camera)
	{
		BaseFOV = Camera->FieldOfView;
		BaseFirstPersonFOV = Camera->FirstPersonFieldOfView;
	}
}

void UFocusZoomComponent::SetZoomCamera(UCameraComponent* NewCamera)
{
	UCameraComponent* Target = NewCamera ? NewCamera : OwnCamera.Get();
	if (Target == Camera)
	{
		return;
	}

	// give the old camera its normal view back
	const float OldAlpha = ZoomAlpha;
	ZoomAlpha = 0.0f;
	ApplyFOV();

	Camera = Target;
	CaptureBaseFOV();

	ZoomAlpha = OldAlpha;
	ApplyFOV();
}

void UFocusZoomComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ZoomAlpha = 0.0f;
	ApplyFOV();

	Super::EndPlay(EndPlayReason);
}

void UFocusZoomComponent::SetZooming(bool bZoom)
{
	if (bWantsZoom == bZoom || !Camera)
	{
		return;
	}

	bWantsZoom = bZoom;
	SetComponentTickEnabled(true);
}

void UFocusZoomComponent::SetBaseFieldOfView(float NewFOV)
{
	BaseFOV = FMath::Clamp(NewFOV, 5.0f, 170.0f);
	ApplyFOV();
}

float UFocusZoomComponent::GetLookScale() const
{
	if (!bScaleLookWithZoom)
	{
		return 1.0f;
	}

	return FMath::Lerp(1.0f, ZoomFOVScale, ZoomAlpha);
}

void UFocusZoomComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float Target = bWantsZoom ? 1.0f : 0.0f;
	ZoomAlpha = FMath::FInterpTo(ZoomAlpha, Target, DeltaTime, bWantsZoom ? ZoomInSpeed : ZoomOutSpeed);

	if (FMath::IsNearlyEqual(ZoomAlpha, Target, 0.001f))
	{
		ZoomAlpha = Target;
		SetComponentTickEnabled(false);
	}

	ApplyFOV();
}

void UFocusZoomComponent::ApplyFOV()
{
	if (Camera)
	{
		const float ZoomedFOV = BaseFOV * FMath::Lerp(1.0f, ZoomFOVScale, ZoomAlpha);
		Camera->SetFieldOfView(ZoomedFOV);

		// arms magnified exactly as much as the world (same tan ratio), or the item in the hand
		// (rendered with the world FOV) drifts away from the hand
		if (bZoomArms)
		{
			const float Magnification = FMath::Tan(FMath::DegreesToRadians(ZoomedFOV * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(BaseFOV * 0.5f));
			const float ArmsFOV = 2.0f * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(BaseFirstPersonFOV * 0.5f)) * Magnification));
			Camera->SetFirstPersonFieldOfView(ArmsFOV);
		}
	}
}

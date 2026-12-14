// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorCameraViewWidget.h"
#include "HorrorPhoneCameraComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorMainPlayerController.h"

void UHorrorCameraViewWidget::SetCameraComponent(UHorrorPhoneCameraComponent* InCamera)
{
	// in the .cpp: TWeakObjectPtr needs the complete component type
	CameraComponent = InCamera;
}

UHorrorPhoneCameraComponent* UHorrorCameraViewWidget::GetCameraComponent() const
{
	return CameraComponent.Get();
}

float UHorrorCameraViewWidget::GetBatteryPercent() const
{
	const UHorrorPhoneCameraComponent* Camera = CameraComponent.Get();
	const AHorrorMainPlayerController* PlayerController = Camera ? Cast<AHorrorMainPlayerController>(Camera->GetOwner()) : nullptr;
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;
	return Phone ? Phone->GetBatteryLevel() : 0.0f;
}

FText UHorrorCameraViewWidget::GetClockText() const
{
	const UHorrorPhoneCameraComponent* Camera = CameraComponent.Get();
	const AHorrorMainPlayerController* PlayerController = Camera ? Cast<AHorrorMainPlayerController>(Camera->GetOwner()) : nullptr;
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;
	return Phone ? Phone->GetClockText() : FText::GetEmpty();
}

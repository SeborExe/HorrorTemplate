// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneCameraApps.h"
#include "HorrorPhoneCameraComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhoneWidget.h"
#include "HorrorPhone.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"

namespace HorrorPhoneCameraAppsPrivate
{
	static UHorrorPhoneCameraComponent* FindPhoneCamera(const UHorrorPhoneApp* App)
	{
		const UHorrorPhoneComponent* PhoneComponent = App ? App->GetPhoneComponent() : nullptr;
		const AActor* OwnerActor = PhoneComponent ? PhoneComponent->GetOwner() : nullptr;
		return OwnerActor ? OwnerActor->FindComponentByClass<UHorrorPhoneCameraComponent>() : nullptr;
	}
}

// ---------------------------------------------------------------- Camera

UHorrorPhoneApp_Camera::UHorrorPhoneApp_Camera()
{
	AppId = TEXT("Camera");
	DisplayName = NSLOCTEXT("HorrorPhone", "CameraApp", "Camera");
	bCloseUp = true;
	bFreeLook = true;
}

UHorrorPhoneCameraComponent* UHorrorPhoneApp_Camera::GetPhoneCamera() const
{
	return HorrorPhoneCameraAppsPrivate::FindPhoneCamera(this);
}

void UHorrorPhoneApp_Camera::OnOpened_Implementation()
{
	if (UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera())
	{
		PhoneCamera->SetCameraWanted(true);
	}
}

void UHorrorPhoneApp_Camera::OnClosed_Implementation()
{
	if (UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera())
	{
		PhoneCamera->SetCameraWanted(false);
	}
}

bool UHorrorPhoneApp_Camera::HandleNavigate_Implementation(FIntPoint Direction)
{
	UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera();
	if (!PhoneCamera || !PhoneCamera->IsInCameraView())
	{
		return false;
	}

	// the camera plays its own sounds
	if (Direction.Y != 0)
	{
		PhoneCamera->StepZoom(Direction.Y);
	}
	else if (Direction.X != 0)
	{
		PhoneCamera->CycleMode(Direction.X);
	}
	return false;
}

bool UHorrorPhoneApp_Camera::HandleSelect_Implementation()
{
	if (UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera())
	{
		PhoneCamera->TakePhoto();
	}
	return false;
}

float UHorrorPhoneApp_Camera::GetLookScale() const
{
	const UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera();
	return PhoneCamera ? PhoneCamera->GetLookScale() : 1.0f;
}

// ---------------------------------------------------------------- Gallery

UHorrorPhoneApp_Gallery::UHorrorPhoneApp_Gallery()
{
	AppId = TEXT("Gallery");
	DisplayName = NSLOCTEXT("HorrorPhone", "GalleryApp", "Gallery");
	bCloseUp = true;
}

UHorrorPhoneCameraComponent* UHorrorPhoneApp_Gallery::GetPhoneCamera() const
{
	return HorrorPhoneCameraAppsPrivate::FindPhoneCamera(this);
}

UHorrorPhoneWidget* UHorrorPhoneApp_Gallery::GetScreen() const
{
	const AHorrorPhone* PhoneActor = GetPhone();
	return PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;
}

int32 UHorrorPhoneApp_Gallery::GetCount() const
{
	const UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera();
	return PhoneCamera ? PhoneCamera->GetPhotoCount() : 0;
}

int32 UHorrorPhoneApp_Gallery::ToPhotoIndex(int32 ShownIndex) const
{
	return GetCount() - 1 - ShownIndex;
}

void UHorrorPhoneApp_Gallery::OnOpened_Implementation()
{
	bOpen = true;
	bViewing = false;
	bDeletePrompt = false;
	SelectedIndex = 0;

	if (UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera())
	{
		PhoneCamera->OnPhotosChanged.AddUniqueDynamic(this, &UHorrorPhoneApp_Gallery::HandlePhotosChanged);
		BoundCamera = PhoneCamera;
	}

	ShowGrid();
}

void UHorrorPhoneApp_Gallery::OnClosed_Implementation()
{
	bOpen = false;
	bViewing = false;
	bDeletePrompt = false;

	if (UHorrorPhoneCameraComponent* PhoneCamera = BoundCamera.Get())
	{
		PhoneCamera->OnPhotosChanged.RemoveDynamic(this, &UHorrorPhoneApp_Gallery::HandlePhotosChanged);
	}
	BoundCamera = nullptr;
}

bool UHorrorPhoneApp_Gallery::HandleNavigate_Implementation(FIntPoint Direction)
{
	const int32 Count = GetCount();
	if (Count == 0 || bDeletePrompt)
	{
		return false;
	}

	// grid: left / right by one, up / down by a row; one photo: any arrow = previous / next
	const int32 Step = bViewing
		? (Direction.X != 0 ? Direction.X : -Direction.Y)
		: (Direction.X != 0 ? Direction.X : -Direction.Y * FMath::Max(Columns, 1));
	const int32 NewIndex = FMath::Clamp(SelectedIndex + Step, 0, Count - 1);
	if (NewIndex == SelectedIndex)
	{
		return false;
	}

	SelectedIndex = NewIndex;
	if (bViewing)
	{
		ShowPhoto();
	}
	else if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->GallerySelectionChanged(SelectedIndex);
	}
	return true;
}

bool UHorrorPhoneApp_Gallery::HandleSelect_Implementation()
{
	if (GetCount() == 0)
	{
		return false;
	}

	if (!bViewing)
	{
		bViewing = true;
		if (UHorrorPhoneWidget* Widget = GetScreen())
		{
			Widget->PlayPageTransition();
		}
		ShowPhoto();
		return true;
	}

	if (!bDeletePrompt)
	{
		SetDeletePrompt(true);
		return true;
	}

	// confirmed: OnPhotosChanged redraws
	SetDeletePrompt(false);
	if (UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera())
	{
		PhoneCamera->DeletePhoto(ToPhotoIndex(SelectedIndex));
	}
	return true;
}

bool UHorrorPhoneApp_Gallery::HandleBack_Implementation()
{
	if (bDeletePrompt)
	{
		SetDeletePrompt(false);
		return true;
	}

	if (bViewing)
	{
		bViewing = false;
		if (UHorrorPhoneWidget* Widget = GetScreen())
		{
			Widget->PlayPageTransition();
		}
		ShowGrid();
		return true;
	}

	return false;
}

void UHorrorPhoneApp_Gallery::HandlePhotosChanged()
{
	if (!bOpen)
	{
		return;
	}

	const int32 Count = GetCount();
	SelectedIndex = FMath::Clamp(SelectedIndex, 0, FMath::Max(Count - 1, 0));

	if (bViewing && Count > 0)
	{
		ShowPhoto();
		return;
	}

	bViewing = false;
	ShowGrid();
}

void UHorrorPhoneApp_Gallery::ShowGrid()
{
	UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera();
	const int32 Count = GetCount();
	SelectedIndex = FMath::Clamp(SelectedIndex, 0, FMath::Max(Count - 1, 0));

	TArray<UTexture2D*> Thumbnails;
	Thumbnails.Reserve(Count);
	for (int32 Shown = 0; Shown < Count; ++Shown)
	{
		Thumbnails.Add(PhoneCamera ? PhoneCamera->GetPhotoTexture(ToPhotoIndex(Shown)) : nullptr);
	}

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->GalleryShowGrid(Thumbnails, SelectedIndex, FMath::Max(Columns, 1));
	}
}

void UHorrorPhoneApp_Gallery::ShowPhoto()
{
	UHorrorPhoneCameraComponent* PhoneCamera = GetPhoneCamera();
	const int32 PhotoIndex = ToPhotoIndex(SelectedIndex);
	if (!PhoneCamera || !PhoneCamera->GetPhotos().IsValidIndex(PhotoIndex))
	{
		return;
	}

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->GalleryShowPhoto(PhoneCamera->GetPhotoTexture(PhotoIndex), PhoneCamera->GetPhotos()[PhotoIndex].Time, SelectedIndex, GetCount());
	}
}

void UHorrorPhoneApp_Gallery::SetDeletePrompt(bool bShow)
{
	bDeletePrompt = bShow;
	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->GalleryDeletePrompt(bShow);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorPhoneApp.h"
#include "HorrorPhoneCameraApps.generated.h"

class UHorrorPhoneCameraComponent;
class UHorrorPhoneWidget;

/**
 *  Camera app: opening it brings the phone to the eyes and switches to the camera view (UHorrorPhoneCameraComponent,
 *  the controller's "PhoneCamera"). Mouse look works. Up / down (wheel) = zoom, left / right = mode (Photo, Flash,
 *  Night), LMB / E = shutter, RMB = back to the home screen.
 */
UCLASS(meta = (DisplayName = "Phone App: Camera"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Camera : public UHorrorPhoneApp
{
	GENERATED_BODY()

public:

	UHorrorPhoneApp_Camera();

	virtual void OnOpened_Implementation() override;
	virtual void OnClosed_Implementation() override;
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) override;
	virtual bool HandleSelect_Implementation() override;
	virtual float GetLookScale() const override;

	UFUNCTION(BlueprintPure, Category="App|Camera")
	UHorrorPhoneCameraComponent* GetPhoneCamera() const;
};

/**
 *  Gallery app: the photos, newest first, as a grid (arrows / wheel move, LMB / E opens one), then one photo at a time
 *  (arrows = previous / next, LMB / E = "Delete photo?", again = delete, RMB = cancel / back to the grid).
 */
UCLASS(meta = (DisplayName = "Phone App: Gallery"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Gallery : public UHorrorPhoneApp
{
	GENERATED_BODY()

public:

	UHorrorPhoneApp_Gallery();

	virtual void OnOpened_Implementation() override;
	virtual void OnClosed_Implementation() override;
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) override;
	virtual bool HandleSelect_Implementation() override;
	virtual bool HandleBack_Implementation() override;

	UFUNCTION(BlueprintPure, Category="App|Gallery")
	UHorrorPhoneCameraComponent* GetPhoneCamera() const;

protected:

	/** Thumbnails per row */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App|Gallery", meta = (ClampMin = 1, ClampMax = 6))
	int32 Columns = 3;

	UFUNCTION()
	void HandlePhotosChanged();

private:

	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneCameraComponent> BoundCamera;

	/** Index in the shown order (0 = newest) */
	int32 SelectedIndex = 0;
	bool bOpen = false;
	bool bViewing = false;
	bool bDeletePrompt = false;

	UHorrorPhoneWidget* GetScreen() const;
	int32 GetCount() const;

	/** Shown order (newest first) -> index in the camera's Photos */
	int32 ToPhotoIndex(int32 ShownIndex) const;

	void ShowGrid();
	void ShowPhoto();
	void SetDeletePrompt(bool bShow);
};

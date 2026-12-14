// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HorrorPhotoTypes.h"
#include "HorrorCameraViewWidget.generated.h"

class UHorrorPhoneCameraComponent;
class UTexture2D;

/**
 *  Base class of the full screen phone camera UI (WBP_CameraView): frame, REC / date, zoom, mode, battery, the
 *  shutter flash and the last photo's thumbnail. Created and added to the viewport by UHorrorPhoneCameraComponent
 *  while the camera view is up; the middle stays see-through (the filter is a post process, not this widget).
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorCameraViewWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetCameraComponent(UHorrorPhoneCameraComponent* InCamera);

	UFUNCTION(BlueprintPure, Category="Camera View")
	UHorrorPhoneCameraComponent* GetCameraComponent() const;

	/** Battery 0-100 (for the battery icon; poll it, e.g. on Tick) */
	UFUNCTION(BlueprintPure, Category="Camera View")
	float GetBatteryPercent() const;

	/** The phone's clock text */
	UFUNCTION(BlueprintPure, Category="Camera View")
	FText GetClockText() const;

	/** The view came up (fade in) */
	UFUNCTION(BlueprintImplementableEvent, Category="Camera View")
	void ViewShown();

	/** The mode or the zoom step changed (also once after View Shown). Zoom = the target magnification */
	UFUNCTION(BlueprintImplementableEvent, Category="Camera View")
	void SettingsChanged(EHorrorCameraMode Mode, float Zoom);

	/** A photo was taken: white flash, shutter, thumbnail. Count / MaxCount = storage */
	UFUNCTION(BlueprintImplementableEvent, Category="Camera View")
	void PhotoTaken(UTexture2D* Photo, int32 Count, int32 MaxCount);

	/** The shutter did nothing: Reason e.g. "Storage full" / "Battery empty" */
	UFUNCTION(BlueprintImplementableEvent, Category="Camera View")
	void PhotoFailed(const FText& Reason);

private:

	TWeakObjectPtr<UHorrorPhoneCameraComponent> CameraComponent;
};

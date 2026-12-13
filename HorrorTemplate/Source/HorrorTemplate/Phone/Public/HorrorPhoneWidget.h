// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HorrorPhoneTypes.h"
#include "HorrorPhoneWidget.generated.h"

class UHorrorPhoneApp;
class UHorrorPhoneComponent;

/**
 *  Base class of the phone's screen UI (WBP_Phone), shown by the phone actor's Screen widget component.
 *  Draws only: UHorrorPhoneComponent owns the state and calls the events below whenever something changes
 *  (and all of them once when the phone is first raised). 540 x 960 px, portrait.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorPhoneWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Set by the phone component when it first finds the widget */
	void SetPhoneComponent(UHorrorPhoneComponent* InPhoneComponent);

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneComponent* GetPhoneComponent() const;

	/** Rebuild the home screen: the visible apps in order (grid, Columns per row) and the highlighted one */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ShowHome(const TArray<UHorrorPhoneApp*>& Apps, int32 SelectedIndex, int32 Columns);

	/** The highlighted app on the home screen changed (index into the ShowHome list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void SelectionChanged(int32 SelectedIndex);

	/** An app was opened: show its page */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void AppOpened(UHorrorPhoneApp* App);

	/** The open app was closed: show the home screen again */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void AppClosed(UHorrorPhoneApp* App);

	/** The LED (flashlight) went on / off */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void FlashlightChanged(bool bOn);

	/** Battery percentage (0-100, whole numbers) or the low battery state changed */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void BatteryChanged(float Percent, bool bLow);

	/** The clock text changed (Set Clock Text on the phone component) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ClockChanged(const FText& Time);

	/** Stowed / Using / Torch, e.g. dim the screen while the phone is held as a flashlight */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ModeChanged(EHorrorPhoneMode Mode);

private:

	TWeakObjectPtr<UHorrorPhoneComponent> PhoneComponent;
};

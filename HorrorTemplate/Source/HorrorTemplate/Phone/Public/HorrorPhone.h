// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "FlashlightItem.h"
#include "HorrorPhone.generated.h"

class UWidgetComponent;
class USceneComponent;
class UUserWidget;

/**
 *  The player's phone: the actor shown in the right hand (spawned and driven by UHorrorPhoneComponent on the
 *  player controller, never picked up into the inventory).
 *  A flashlight item, so the LED light, the battery drain and the low battery flicker come from AFlashlightItem,
 *  and the stalker sees its light like any carried flashlight (UHorrorLightLibrary::GetCarriedLight).
 *  Mesh (root, SM_Phone): the screen faces -X, length along Z, pivot in the middle of the body.
 *  Screen: world space widget component over the glass (Widget Class = WBP_Phone, parent UHorrorPhoneWidget).
 *  Grip: where the right wrist (hand_r) goes; the hand's rotation comes from HandFingerDirection / HandPalmDirection
 *  (in the Grip's space), turned into a bone rotation by UHorrorPlayerAnimInstance from the skeleton's finger bones.
 *  Mesh and Screen are First Person primitives (drawn with the arms' first person FOV / scale).
 *  Not saved by itself (the battery is saved by UHorrorPhoneComponent).
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AHorrorPhone : public AFlashlightItem
{
	GENERATED_BODY()

	/** The screen UI (world space widget lying on the glass) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> Screen;

	/** Target transform of the hand_r bone while the phone is held */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Grip;

protected:

	/**
	 *  Multiplies the screen's colours (the widget component's Tint Color And Opacity). Unlit screens look blown out in
	 *  a dark room: the screen material (M_PhoneScreen) also cancels the camera's eye adaptation, this tunes the rest
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone", meta = (ClampMin = 0, ClampMax = 4))
	float ScreenBrightness = 1.0f;

	/** Screen Brightness is multiplied by this while the battery is low (power saving) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone", meta = (ClampMin = 0, ClampMax = 1))
	float LowBatteryScreenScale = 0.75f;

	/**
	 *  Where the right hand's fingers point while holding the phone, in the Grip's space (phone axes: X = out of the
	 *  back, Y = right, Z = up). Default: up and to the left edge
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand")
	FVector HandFingerDirection = FVector(0.0, -0.7, 0.7);

	/** Where the palm faces, in the Grip's space. Default: towards the phone's back (-X), the hand is behind it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand")
	FVector HandPalmDirection = FVector(-1.0, 0.0, 0.0);

public:

	/** Constructor */
	AHorrorPhone(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:

	/** Makes the meshes first person primitives */
	virtual void BeginPlay() override;

public:

	/** No light with an empty battery */
	virtual void TurnOn() override;

	/** Public again (AFlashlightItem overrides it as protected), so the phone component can switch the LED off */
	virtual void TurnOff() override;

	/** Sets the battery charge (0-100). Switches the light off at 0 */
	UFUNCTION(BlueprintCallable, Category="Item|Battery")
	void SetBatteryLevel(float NewLevel);

	/** Sets ScreenBrightness and applies it to the screen (e.g. dim it on a low battery) */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void SetScreenBrightness(float NewBrightness);

	/** Dims the screen to Low Battery Screen Scale (the phone component calls it with the low battery state) */
	void SetLowPowerDim(bool bDim);

	/** Shows / hides the screen UI. Off = the dark glass of the mesh (a dead phone) */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void SetScreenOn(bool bOn);

	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsScreenOn() const { return bScreenOn; }

	/** The screen's user widget (WBP_Phone), or null before the widget component created it */
	UFUNCTION(BlueprintPure, Category="Phone")
	UUserWidget* GetScreenWidget() const;

	FVector GetHandFingerDirection() const { return HandFingerDirection; }
	FVector GetHandPalmDirection() const { return HandPalmDirection; }

	UWidgetComponent* GetScreen() const { return Screen; }
	USceneComponent* GetGrip() const { return Grip; }

	// ISaveKitSaveable: the phone component saves the battery, the spawned actor itself is never saved
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;

private:

	bool bScreenOn = true;
	bool bLowPowerDim = false;

	/** Screen Brightness (x Low Battery Screen Scale while dimmed) onto the screen's tint */
	void ApplyScreenTint();
};

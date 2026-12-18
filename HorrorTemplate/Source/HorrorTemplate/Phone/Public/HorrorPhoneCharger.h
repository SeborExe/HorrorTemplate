// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractiveObject.h"
#include "HorrorPhoneCharger.generated.h"

class APlayerController;
class UHorrorPhoneComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  A phone charger (wall plug, desk dock): E leaves the player's phone on it, E again takes it back.
 *  While it lies here the phone is not in the pocket (TAB does nothing, calls wait) and charges Charge Rate percent per
 *  second, but only while Power Circuit has power (UPowerSubsystem / AFuseBox; empty = always powered).
 *  PhoneMesh (hidden until the phone is here) shows the phone on the charger; StatusLight glows Charging Color while
 *  it charges and Full Color at 100%, off without power.
 *  bHoldsPhone is saved with the level (and can be ticked on the instance: the level starts with the phone charging).
 *  The phone component (UHorrorPhoneComponent on the player controller) does the charging; this actor only shows it.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AHorrorPhoneCharger : public AInteractiveObject
{
	GENERATED_BODY()

public:

	AHorrorPhoneCharger();

	// IInteractableInterface
	virtual FText GetInteractionText_Implementation() const override;

	// AInteractiveObject: nothing to do without a phone (not found yet in the story, or on another charger)
	virtual bool IsInteractionAvailable_Implementation() const override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

	virtual void Tick(float DeltaSeconds) override;

	/** Power Circuit has power */
	UFUNCTION(BlueprintPure, Category="Charger")
	bool IsPowered() const;

	/** The player's phone lies here */
	UFUNCTION(BlueprintPure, Category="Charger")
	bool HoldsPhone() const { return bHoldsPhone; }

	/** The phone lies here and there is power */
	UFUNCTION(BlueprintPure, Category="Charger")
	bool IsCharging() const { return bHoldsPhone && IsPowered(); }

	/** Battery percent per second while charging */
	float GetChargeRate() const { return ChargeRate; }

	/** Puts the player's phone here / gives it back from a script (no sound). False when the phone can't go here now */
	UFUNCTION(BlueprintCallable, Category="Charger")
	bool SetPhoneOnCharger(bool bOnCharger);

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> ChargerMesh;

	/** The phone lying on the charger (give it SM_Phone and place it). Shown only while the phone is here */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> PhoneMesh;

	/** Small charging LED */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UPointLightComponent> StatusLight;

	/** Power circuit of the socket, e.g. Power.House.Ground. Empty = always powered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Charger")
	FGameplayTag PowerCircuit;

	/** Battery percent per second while the phone charges here (1 = empty to full in 100 s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Charger", meta = (ClampMin = 0.01))
	float ChargeRate = 1.0f;

	/** The phone lies here. Tick it on an instance to start the level with the phone charging. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Charger")
	bool bHoldsPhone = false;

	/** Prompt without the phone, e.g. "Charge phone" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charger|Text")
	FText PlaceText;

	/** Prompt with the phone here and power; {0} = battery percent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charger|Text")
	FText TakeText;

	/** Prompt with the phone here and no power */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charger|Text")
	FText TakeNoPowerText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Charger|Light")
	FLinearColor ChargingColor = FLinearColor(1.0f, 0.25f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Charger|Light")
	FLinearColor FullColor = FLinearColor(0.1f, 1.0f, 0.2f);

	/** Played at the charger when the phone is put on / taken off. Empty = Project Settings -> Horror Template -> Phone Charger Sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charger")
	TObjectPtr<USoundBase> PlugSound;

	/** The phone was put on (true) or taken off (false) the charger, also from a script or a load (animate a cable, ...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Charger", meta = (DisplayName = "Phone Changed"))
	void BP_OnPhoneChanged(bool bPhoneHere);

	virtual void BeginPlay() override;

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	/** The player's phone component (InteractingController's, else the first local player's) */
	UHorrorPhoneComponent* FindPhoneComponent(const APlayerController* InteractingController = nullptr) const;

	/** Puts the phone here / takes it (bInstant = no sound). False when the phone component refused */
	bool ApplyPhoneOnCharger(UHorrorPhoneComponent* PhoneComponent, bool bOnCharger, bool bInstant);

	/** Phone mesh and status light from the state */
	void UpdateVisuals();
};

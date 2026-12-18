// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InteractiveObject.h"
#include "HorrorBatteryPickup.generated.h"

class ALightItem;
class APlayerController;
class USoundBase;
class UStaticMeshComponent;

/**
 *  Batteries lying around: E puts them into the player's flashlight (the light item in the inventory with the emptiest
 *  battery, not infinite) and, with bChargesPhone, the phone. Used up after that (hidden, saved with the level).
 *  Refused (Interaction Denied, Denied Comment) while nothing needs them: no light item, or everything is full.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AHorrorBatteryPickup : public AInteractiveObject
{
	GENERATED_BODY()

public:

	AHorrorBatteryPickup();

	// AInteractiveObject: used up = nothing to do
	virtual bool IsInteractionAvailable_Implementation() const override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

	UFUNCTION(BlueprintPure, Category="Battery")
	bool IsUsedUp() const { return bUsedUp; }

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> BatteryMesh;

	/** Battery percent added (100 = empty to full) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battery", meta = (ClampMin = 1, ClampMax = 100))
	float ChargeAmount = 100.0f;

	/** Charges the flashlight (light items in the inventory) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battery")
	bool bChargesFlashlight = true;

	/** Charges the phone too (a power bank) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battery")
	bool bChargesPhone = false;

	/** Played at the pickup. Empty = Project Settings -> Horror Template -> Item Pickup Sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battery")
	TObjectPtr<USoundBase> PickupSound;

	/** Taken. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category="Battery")
	bool bUsedUp = false;

	virtual void BeginPlay() override;

	// AInteractiveObject
	virtual bool IsInteractionRefused(const APlayerController* InteractingController) const override;
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	/** The light item that needs the batteries most, or null */
	ALightItem* FindLightToCharge(const APlayerController* InteractingController) const;

	/** The phone can take charge */
	bool CanChargePhone(const APlayerController* InteractingController) const;

	/** Hidden, no collision, no outline once used up */
	void ApplyUsedUp();
};

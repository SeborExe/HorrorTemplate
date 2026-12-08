// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractiveObject.h"
#include "FuseBox.generated.h"

class UStaticMeshComponent;
class USoundBase;

/**
 *  Fuse box / breaker panel: owns the power of its Circuits (e.g. Power.House) and saves it.
 *
 *  Power outage: call Trip Power from a script (event trigger's "Event Triggered", level Blueprint,
 *  dialogue, ...). The lamps on those circuits sputter and die, PowerDownSound plays, the player gets
 *  FearOnPowerLoss and Event.Power.Lost is reported (context: the circuits + InteractableTag).
 *
 *  Fixing it: the player presses E on the box while the power is out. Set RequiredItemTag
 *  (e.g. Item.Fuse) to need a fuse - consumed by default and needed again after every outage
 *  (bStayUnlocked = false). Then the power comes back: PowerUpSound, Event.Power.Restored.
 *
 *  Minigame hook: untick bRestoreOnInteract - E then only fires "Fuse Box Used" (after the fuse
 *  check); run the minigame from there and call Restore Power when it is solved.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AFuseBox : public AInteractiveObject
{
	GENERATED_BODY()

public:

	AFuseBox();

	// IInteractableInterface
	virtual void OnInteract_Implementation(APlayerController* InteractingController) override;
	virtual FText GetInteractionText_Implementation() const override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

	/** Power outage on all Circuits. bInstant: lamps go dark at once, no sound or fear */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box")
	void TripPower(bool bInstant = false);

	/** Power back on all Circuits (call it when a minigame is solved). bInstant: no sputter, no sound */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box")
	void RestorePower(bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "Fuse Box")
	bool IsPowered() const { return bPowered; }

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FuseBoxMesh;

	/** Circuits this box feeds, e.g. Power.House (covers Power.House.*). Lamps pick a circuit in their Lamp component */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuse Box")
	FGameplayTagContainer Circuits;

	/** Power at level start. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Fuse Box")
	bool bPowered = true;

	/** E restores the power right away. False = E fires "Fuse Box Used" and a minigame calls Restore Power */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box")
	bool bRestoreOnInteract = true;

	/** E while powered cuts the power (the player flips the main switch) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box")
	bool bPlayerCanCutPower = false;

	/** Fear added when the power goes out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnPowerLoss = 0.25f;

	/** Played when the power goes out (breaker snap, hum dying) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	TObjectPtr<USoundBase> PowerDownSound;

	/** Played when the power comes back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	TObjectPtr<USoundBase> PowerUpSound;

	/** Play the power sounds in 2D (heard everywhere) instead of at the box */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	bool bPowerSoundsIn2D = true;

	/** Prompt while the power is out, e.g. "Restore power". Falls back to InteractionText */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText RestoreText;

	/** Prompt while powered, e.g. "Cut power" (only with bPlayerCanCutPower). Empty = no prompt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText PoweredText;

	/** The power went out (TripPower). Animate the lever, spark VFX, ... */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Power Lost"))
	void BP_OnPowerLost(bool bInstant);

	/** The power came back (RestorePower) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Power Restored"))
	void BP_OnPowerRestored(bool bInstant);

	/** E with bRestoreOnInteract off (fuse check passed): start the minigame here, call Restore Power when solved */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Fuse Box Used"))
	void BP_OnFuseBoxUsed(APlayerController* InteractingController);

	virtual void BeginPlay() override;

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	/** Pushes bPowered to the power subsystem */
	void ApplyPowerState(bool bInstant);

	void PlayPowerSound(USoundBase* Sound) const;

	/** Event.Power.Lost / Restored with the circuits + InteractableTag as context */
	void ReportPowerEvent(const FGameplayTag& EventTag, AActor* InstigatorActor) const;
};

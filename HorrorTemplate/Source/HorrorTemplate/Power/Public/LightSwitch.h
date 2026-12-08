// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InteractiveObject.h"
#include "LightSwitch.generated.h"

class UStaticMeshComponent;
class USoundBase;

/**
 *  A wall switch: E flips it and switches the linked lamps (actors with a ULampComponent) on or off.
 *  The switch flips even without power - the lamps simply stay dark until the fuse box is fixed.
 *
 *  Place it, give SwitchMesh a mesh, add the lamps to Lamps. bIsOn is the start state and is saved.
 *  Animate the toggle in "Switch Toggled" (rotate the rocker) or leave it to the click sound.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API ALightSwitch : public AInteractiveObject
{
	GENERATED_BODY()

public:

	ALightSwitch();

	// IInteractableInterface
	virtual FText GetInteractionText_Implementation() const override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

	/** Sets the switch (and its lamps), e.g. from a script. bInstant: no sound */
	UFUNCTION(BlueprintCallable, Category = "Light Switch")
	void SetSwitchOn(bool bOn, bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "Light Switch")
	bool IsSwitchOn() const { return bIsOn; }

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SwitchMesh;

	/** Lamp actors (each with a Lamp component) this switch controls */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Light Switch")
	TArray<TObjectPtr<AActor>> Lamps;

	/** On at level start. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Light Switch")
	bool bIsOn = true;

	/** Played at the switch when flipped */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Switch")
	TObjectPtr<USoundBase> ClickSound;

	/** Prompt while on, e.g. "Turn off". Falls back to InteractionText */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Switch|Text")
	FText OnText;

	/** Prompt while off, e.g. "Turn on". Falls back to InteractionText */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Switch|Text")
	FText OffText;

	/** The switch flipped: animate the rocker here. Also fires (bInstant) when the level starts or a save loads */
	UFUNCTION(BlueprintImplementableEvent, Category = "Light Switch", meta = (DisplayName = "Switch Toggled"))
	void BP_OnSwitchToggled(bool bNowOn, bool bInstant);

	virtual void BeginPlay() override;

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	/** Pushes bIsOn to the lamps */
	void ApplyToLamps(bool bInstant);
};

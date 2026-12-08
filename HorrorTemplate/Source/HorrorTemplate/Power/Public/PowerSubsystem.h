// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "PowerSubsystem.generated.h"

/** Circuit, powered, bInstant (no flicker - level start / loading) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCircuitPowerChanged, FGameplayTag /*Circuit*/, bool /*bPowered*/, bool /*bInstant*/);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCircuitPowerChangedSignature, FGameplayTag, Circuit, bool, bPowered);

/**
 *  Which power circuits have electricity. Circuits are gameplay tags (e.g. Power.House.Ground) and
 *  work as a hierarchy: cutting Power.House also cuts Power.House.Ground and Power.House.Upstairs.
 *  A circuit nobody has cut is powered; an empty tag is always powered.
 *
 *  The state is owned and saved by AFuseBox actors, which push it here; lamps (ULampComponent)
 *  listen to OnCircuitPowerChanged. Scripts can call Set Circuit Powered directly too (not saved).
 */
UCLASS()
class HORRORTEMPLATE_API UPowerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** True when Circuit and every parent circuit are powered */
	UFUNCTION(BlueprintPure, Category = "Power")
	bool IsCircuitPowered(FGameplayTag Circuit) const;

	/** Powers or cuts a circuit (and its children). bInstant: lamps switch without flicker */
	UFUNCTION(BlueprintCallable, Category = "Power")
	void SetCircuitPowered(FGameplayTag Circuit, bool bPowered, bool bInstant = false);

	/** Native listeners (lamps): circuit, powered, instant */
	FOnCircuitPowerChanged OnCircuitPowerChanged;

	/** Blueprint listeners */
	UPROPERTY(BlueprintAssignable, Category = "Power")
	FCircuitPowerChangedSignature OnCircuitPowerChangedBP;

	/** The power subsystem of WorldContextObject's world */
	static UPowerSubsystem* Get(const UObject* WorldContextObject);

private:

	/** Circuits explicitly set; absent = powered */
	TMap<FGameplayTag, bool> CircuitStates;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#include "PowerSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UPowerSubsystem* UPowerSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UPowerSubsystem>() : nullptr;
}

bool UPowerSubsystem::IsCircuitPowered(FGameplayTag Circuit) const
{
	if (!Circuit.IsValid())
	{
		return true;
	}

	// cut if this circuit or any parent of it is cut (Power.House.Ground matches Power.House)
	for (const TPair<FGameplayTag, bool>& State : CircuitStates)
	{
		if (!State.Value && Circuit.MatchesTag(State.Key))
		{
			return false;
		}
	}

	return true;
}

void UPowerSubsystem::SetCircuitPowered(FGameplayTag Circuit, bool bPowered, bool bInstant)
{
	if (!Circuit.IsValid())
	{
		return;
	}

	const bool* Current = CircuitStates.Find(Circuit);
	if (Current && *Current == bPowered)
	{
		return;
	}

	CircuitStates.Add(Circuit, bPowered);

	OnCircuitPowerChanged.Broadcast(Circuit, bPowered, bInstant);
	OnCircuitPowerChangedBP.Broadcast(Circuit, bPowered);
}

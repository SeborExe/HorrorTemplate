// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorNoise.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FHorrorNoiseSignature, FVector, Location, float, Loudness, AActor*, Instigator, FName, Tag);

/**
 *  Every gameplay noise (footsteps, item impacts, doors) goes through here: it is reported to AI
 *  hearing (UAISense_Hearing, so an AI Perception component with a Hearing sense hears it; Loudness
 *  scales the listener's hearing range) and broadcast on OnNoise for scripted reactions.
 *
 *  Debug: console "Horror.Noise.Debug 1" draws a sphere per noise, radius = Loudness × Horror.Noise.DebugRange.
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorNoiseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Any noise in this world */
	UPROPERTY(BlueprintAssignable, Category = "Noise")
	FHorrorNoiseSignature OnNoise;

	/** Reports and broadcasts a noise. Loudness 0..1 (1 = heard at a listener's full hearing range) */
	void MakeNoise(const FVector& Location, float Loudness, AActor* Instigator, FName Tag);
};

/** Blueprint / C++ entry point for noises */
UCLASS()
class HORRORTEMPLATE_API UHorrorNoiseLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  A noise AI can hear. Loudness 0..1 scales the listener's hearing range (0.3 ≈ a walking step,
	 *  1 = a slam). Instigator: who / what made it. Tag: what it was (Footstep, Impact, Door, ...)
	 */
	UFUNCTION(BlueprintCallable, Category = "Noise", meta = (WorldContext = "WorldContextObject"))
	static void ReportNoise(const UObject* WorldContextObject, FVector Location, float Loudness, AActor* Instigator, FName Tag = NAME_None);

	/** The noise subsystem of this world (bind On Noise to react to noises in Blueprint) */
	UFUNCTION(BlueprintPure, Category = "Noise", meta = (WorldContext = "WorldContextObject"))
	static UHorrorNoiseSubsystem* GetNoiseSubsystem(const UObject* WorldContextObject);
};

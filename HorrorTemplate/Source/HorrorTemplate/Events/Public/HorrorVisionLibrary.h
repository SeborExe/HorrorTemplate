// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HorrorVisionLibrary.generated.h"

class AActor;
class APlayerController;

/** How the player currently sees something */
UENUM(BlueprintType)
enum class EWatchState : uint8
{
	/** Off screen, behind something, too far, or not rendered */
	NotVisible,
	/** On screen and not hidden behind anything, but away from the centre */
	Peripheral UMETA(DisplayName = "Peripheral (on screen)"),
	/** On screen, not hidden, and within the look angle of the screen centre */
	LookedAt UMETA(DisplayName = "Looked At")
};

/**
 *  "Can the player see this?" - shared by UWatchableComponent and AJumpscareActor.
 *
 *  A point counts as seen when it projects inside the player's viewport and a Visibility trace
 *  from the camera reaches it (the player pawn, everything attached to it - held / inspected
 *  items - and the tested actor itself are ignored). Seen points within LookAngle degrees of the
 *  view direction count as looked at. An actor is tested at three points of its visible meshes'
 *  bounds (centre, upper, lower), so something peeking from behind a door frame still counts.
 *
 *  Glass and other see-through meshes must ignore the Visibility channel, or they hide what's behind.
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorVisionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  How the player sees Actor. LookAngle: degrees from the screen centre that count as looking at it.
	 *  MaxDistance 0 = no limit. bRequireRendered: also require the engine to have rendered one of its
	 *  meshes recently (cheap early out; turn off for hidden actors, e.g. a jumpscare before it appears)
	 */
	UFUNCTION(BlueprintPure, Category = "Vision", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static EWatchState GetActorWatchState(const UObject* WorldContextObject, AActor* Actor, float LookAngle = 10.0f, float MaxDistance = 0.0f, bool bRequireRendered = true, int32 PlayerIndex = 0);

	/** How the player sees a world location. IgnoreActor is skipped by the occlusion trace (e.g. the actor the point belongs to) */
	UFUNCTION(BlueprintPure, Category = "Vision", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static EWatchState GetLocationWatchState(const UObject* WorldContextObject, FVector Location, float LookAngle = 10.0f, float MaxDistance = 0.0f, AActor* IgnoreActor = nullptr, int32 PlayerIndex = 0);

	/** Test points of an actor: centre, upper and lower part of its visible meshes' bounds (or its location when it has none) */
	static void GatherActorWatchPoints(const AActor* Actor, TArray<FVector>& OutPoints);

	/** True when one of the actor's visible meshes was rendered within the last 0.2 s */
	static bool WasActorRendered(const AActor* Actor);

	/** Best state over Points as seen by PlayerController (LookedAt beats Peripheral beats NotVisible) */
	static EWatchState EvaluatePoints(const APlayerController* PlayerController, TConstArrayView<FVector> Points, float LookAngle, float MaxDistance, const AActor* IgnoreActor);
};

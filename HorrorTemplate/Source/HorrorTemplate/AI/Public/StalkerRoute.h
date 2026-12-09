// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StalkerTypes.h"
#include "StalkerRoute.generated.h"

class UBillboardComponent;
class USceneComponent;

/**
 *  A path for the stalker to walk: place it in the level, add Waypoints and drag their diamonds in the
 *  viewport (locations are relative to this actor). Each point can make the stalker stand for a while and
 *  look around. Mode: Loop / PingPong / Once / Random.
 *
 *  Unpredictability (so the player can't learn the pattern): Random mode picks the next point at random;
 *  ReverseChance turns a Loop / PingPong around at a point now and then; WaitTimeVariance stretches or
 *  shortens every stop; RandomPauseChance makes it stop and look around at points that have no wait.
 *
 *  Used by AStalkerCharacter (Start Route, or Follow Route from a script). In game the route is drawn with
 *  "Horror.Stalker.Debug 1".
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AStalkerRoute : public AActor
{
	GENERATED_BODY()

public:

	AStalkerRoute();

	UFUNCTION(BlueprintPure, Category = "Stalker Route")
	int32 GetNumPoints() const { return Waypoints.Num(); }

	/** World location of point Index */
	UFUNCTION(BlueprintPure, Category = "Stalker Route")
	FVector GetPointLocation(int32 Index) const;

	/** The point closest to Location */
	UFUNCTION(BlueprintPure, Category = "Stalker Route")
	int32 FindNearestPoint(FVector Location) const;

	const FStalkerWaypoint* GetPoint(int32 Index) const { return Waypoints.IsValidIndex(Index) ? &Waypoints[Index] : nullptr; }

	EStalkerRouteMode GetMode() const { return Mode; }

	/**
	 *  Next point after Index (PreviousIndex = the one before it, for Random). Direction (+1 / -1) flips at
	 *  the ends in PingPong and on a ReverseChance roll. INDEX_NONE = the end (Once)
	 */
	int32 GetNextPoint(int32 Index, int32 PreviousIndex, int32& Direction) const;

	/** BaseWait ± WaitTimeVariance */
	float RandomizeWait(float BaseWait) const;

	/** At a point with no wait: true (and a time) when it stops anyway */
	bool RollRandomPause(float& OutPauseTime) const;

	/** Draws the route for Duration seconds */
	void DrawRoute(float Duration) const;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route")
	TArray<FStalkerWaypoint> Waypoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route")
	EStalkerRouteMode Mode = EStalkerRouteMode::Loop;

	/** Loop / PingPong: chance at each point to turn around and walk the route the other way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route|Randomness", meta = (ClampMin = 0, ClampMax = 1))
	float ReverseChance = 0.15f;

	/** Every stop lasts WaitTime × (1 ± this), e.g. 0.4 = 60 %..140 % */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route|Randomness", meta = (ClampMin = 0, ClampMax = 1))
	float WaitTimeVariance = 0.4f;

	/** Chance to stop and look around at a point that has no WaitTime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route|Randomness", meta = (ClampMin = 0, ClampMax = 1))
	float RandomPauseChance = 0.2f;

	/** Length of such a stop (random between min and max) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route|Randomness", meta = (ClampMin = 0, Units = "s"))
	float RandomPauseMin = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route|Randomness", meta = (ClampMin = 0, Units = "s"))
	float RandomPauseMax = 4.0f;

#if WITH_EDITORONLY_DATA
	/** Editor icon, so the route can be clicked in the viewport */
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif
};

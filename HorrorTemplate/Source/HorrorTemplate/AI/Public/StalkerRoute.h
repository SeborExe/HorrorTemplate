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
 *  look around. Mode: Loop / PingPong / Once.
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

	/** Next point after Index; Direction (+1 / -1) flips at the ends in PingPong. INDEX_NONE = the end (Once) */
	int32 GetNextPoint(int32 Index, int32& Direction) const;

	/** Draws the route for Duration seconds */
	void DrawRoute(float Duration) const;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route")
	TArray<FStalkerWaypoint> Waypoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker Route")
	EStalkerRouteMode Mode = EStalkerRouteMode::Loop;

#if WITH_EDITORONLY_DATA
	/** Editor icon, so the route can be clicked in the viewport */
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;
#endif
};

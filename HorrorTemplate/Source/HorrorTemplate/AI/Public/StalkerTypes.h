// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "StalkerTypes.generated.h"

/** What the stalker is doing right now */
UENUM(BlueprintType)
enum class EStalkerState : uint8
{
	/** Switched off: no moving, no senses (waiting for a script to Activate it) */
	Dormant,
	/** Standing, senses on */
	Idle,
	/** Walking a route */
	Patrol,
	/** Going where a script sent it (Go To) */
	ScriptedMove,
	/** Going to check a noise or something it half-saw */
	Investigate,
	/** Running after the player */
	Chase,
	/** Lost the player: walking around the last known place */
	Search,
	/** Looking into a hiding spot */
	CheckHidingSpot,
	/** Got the player: jumpscare, then game over */
	Catching,
	/** Walking away (Leave To), senses off; despawns at the end if asked */
	Leaving
};

/**
 *  Intelligence preset of a stalker: sets its sight, hearing, search and hiding spot settings at once.
 *  None = no preset, the settings are used as set by hand
 */
UENUM(BlueprintType)
enum class EStalkerIntelligence : uint8
{
	/** No preset: the Sight / Hearing / Search / Hiding Spots settings as set in the Details panel */
	None,
	/** Half blind, half deaf, forgets fast, never looks into hiding spots */
	SuperStupid UMETA(DisplayName = "Super Stupid"),
	/** Short senses, short searches, rarely checks hiding spots, ignores flashlight spots */
	Stupid,
	/** The default values */
	Normal,
	/** Sharp senses, long searches, checks hiding spots often, notices flashlight spots fast */
	Smart,
	/** Sees and hears far, barely fooled by darkness or a held breath, searches for a long time */
	Genius
};

/** How fast a scripted move goes */
UENUM(BlueprintType)
enum class EStalkerPace : uint8
{
	Walk,
	Hurry,
	Run
};

/** What the route does after its last point */
UENUM(BlueprintType)
enum class EStalkerRouteMode : uint8
{
	/** Back to the first point, forever */
	Loop,
	/** Back along the same points, forever */
	PingPong,
	/** Stops at the last point (On Route Finished), then stands there */
	Once,
	/** Each time a random other point: never the same one twice, and (3+ points) not straight back */
	Random
};

/** One point of a route */
USTRUCT(BlueprintType)
struct FStalkerWaypoint
{
	GENERATED_BODY()

	/** Relative to the route actor. Drag the diamond in the viewport */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint", meta = (MakeEditWidget))
	FVector Location = FVector::ZeroVector;

	/** Seconds to stand here before going on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint", meta = (ClampMin = 0, Units = "s"))
	float WaitTime = 0.0f;

	/** Turn the head around while standing (only with WaitTime > 0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
	bool bLookAround = false;
};

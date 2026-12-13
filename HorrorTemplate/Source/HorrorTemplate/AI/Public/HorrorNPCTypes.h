// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StalkerTypes.h"
#include "HorrorNPCTypes.generated.h"

class AStalkerRoute;
class UDialogueAsset;
class USoundBase;

/** What a non-hostile character (AHorrorNPC) is doing */
UENUM(BlueprintType)
enum class EHorrorNPCState : uint8
{
	/** Standing (where it was sent, or where its route ended) */
	Idle,
	/** Walking a route (AStalkerRoute) */
	Route,
	/** Going where a script sent it (Go To) */
	GoTo,
	/** Walking away (Leave To); hidden at the end if asked */
	Leaving,
	/** Talking with the player: stands and faces them, then goes back to what it was doing */
	Talking
};

/** How an NPC reacts to the player around it */
UENUM(BlueprintType)
enum class EHorrorNPCAttention : uint8
{
	/** A normal person: glances at the player when they come close, turns to them now and then */
	Normal,
	/** Stares at the player all the time (head, and the body while standing), wherever they are */
	Stare,
	/** Takes no notice of the player at all: no looks, no turning, no barks (talking still works if enabled) */
	Ignore
};

/** Something that happens the moment the player isn't looking (script hooks for creepy moments) */
UENUM(BlueprintType)
enum class EHorrorNPCUnseenAction : uint8
{
	None,
	/** Disappears (hidden, no collision) */
	Vanish,
	/** Moves to a set place (shown if it was hidden) - only when that place is out of view too */
	Appear
};

/** A short line an NPC says on its own (a bark): a subtitle with its name, optionally voiced from its head */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorNPCLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC", meta = (MultiLine = true))
	FText Text;

	/** Recorded line, played in 3D from the NPC's head. Optional */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TObjectPtr<USoundBase> Voice;

	/** Seconds on screen. 0 = automatic: the voice's length, or the reading time of the text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC", meta = (ClampMin = 0, Units = "s"))
	float Duration = 0.0f;

	bool IsEmpty() const { return Text.IsEmpty() && !Voice; }
};

/** One dialogue of an NPC and when it is used. The first entry that fits wins, else the Dialogue component's own */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorNPCDialogue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TObjectPtr<UDialogueAsset> Dialogue;

	/** Story flags (tags granted by quests) that must all be set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FGameplayTagContainer RequiredStoryTags;

	/** Story flags of which none may be set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FGameplayTagContainer BlockedByStoryTags;

	/** Only for the first talk with this NPC (Talk Count 0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	bool bFirstTalkOnly = false;
};

/** What a save keeps of an NPC's behaviour besides its transform (filled in OnPreSave) */
USTRUCT()
struct FHorrorNPCSaveState
{
	GENERATED_BODY()

	/** Filled by a save (false: nothing to restore) */
	UPROPERTY(SaveGame)
	bool bValid = false;

	UPROPERTY(SaveGame)
	bool bPresent = true;

	/** Never Talking: a talk is saved as what it was doing before */
	UPROPERTY(SaveGame)
	EHorrorNPCState State = EHorrorNPCState::Idle;

	/** A route placed in the level (saved as its path) */
	UPROPERTY(SaveGame)
	TObjectPtr<AStalkerRoute> Route;

	UPROPERTY(SaveGame)
	int32 RouteIndex = INDEX_NONE;

	UPROPERTY(SaveGame)
	int32 PreviousRouteIndex = INDEX_NONE;

	UPROPERTY(SaveGame)
	int32 RouteDirection = 1;

	/** Go To / Leave To target */
	UPROPERTY(SaveGame)
	FVector MoveGoal = FVector::ZeroVector;

	UPROPERTY(SaveGame)
	EStalkerPace MovePace = EStalkerPace::Walk;

	UPROPERTY(SaveGame)
	bool bHideOnArrival = false;
};

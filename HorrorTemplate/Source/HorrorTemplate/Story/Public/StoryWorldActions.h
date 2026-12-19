// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Dialogue/DialogueAction.h"
#include "StalkerTypes.h"
#include "HorrorNPCTypes.h"
#include "StoryWorldActions.generated.h"

class AActor;
class AFuseBox;
class ADoorActor;
class AHorrorNPC;
class AStalkerCharacter;

/**
 *  Story actions that act on the level: power, the stalker, NPCs, doors, props, scene text, the end of a chapter.
 *  Like the actions in StoryDialogueActions.h they are UDialogueAction, so they work in two places:
 *   - Event Trigger -> Reactions -> Actions (AHorrorEventTrigger), the usual way to script a chapter;
 *   - a dialogue Option node -> Actions (e.g. the neighbour leaves after the talk).
 *  Level actors are soft references: pick them with the eyedropper in a placed Event Trigger. A dialogue asset can
 *  point at actors of the map it is played in. An empty / missing reference logs a warning and does nothing.
 */

/** What the Power action does */
UENUM(BlueprintType)
enum class EHorrorPowerCommand : uint8
{
	/** Power goes out (flicker, sound, fear when not instant) */
	Trip,
	/** Power comes back */
	Restore
};

/** Trips or restores the power of a fuse box (its circuit), or of a circuit tag directly */
UCLASS(meta = (DisplayName = "Power"))
class HORRORTEMPLATE_API UDialogueAction_Power : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power")
	EHorrorPowerCommand Command = EHorrorPowerCommand::Trip;

	/** The fuse box. Empty = Circuit below (UPowerSubsystem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power")
	TSoftObjectPtr<AFuseBox> FuseBox;

	/** Used only when Fuse Box is empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power", meta = (Categories = "Power"))
	FGameplayTag Circuit;

	/** At once, without the flicker and sounds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Power")
	bool bInstant = false;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A script command for the stalker (AStalkerCharacter) */
UENUM(BlueprintType)
enum class EHorrorStalkerCommand : uint8
{
	/** Shows it and starts its default behaviour (route or standing) */
	Activate,
	/** Stops everything; Hide also makes it invisible */
	Deactivate,
	/** Teleports it to Target and shows it (Activate After Appear: start its default behaviour) */
	AppearAt UMETA(DisplayName = "Appear At"),
	/** Walks the route in Target (an AStalkerRoute) */
	FollowRoute UMETA(DisplayName = "Follow Route"),
	/** Goes to Target, then stands */
	GoTo UMETA(DisplayName = "Go To"),
	/** Goes to check Target as if it heard something there */
	Investigate,
	/** Searches around Target for Duration (Radius), looking into hiding spots */
	SearchArea UMETA(DisplayName = "Search Area"),
	/** Looks into the hiding spot in Target */
	CheckHidingSpot UMETA(DisplayName = "Check Hiding Spot"),
	/** Chases the player at once */
	StartChase UMETA(DisplayName = "Start Chase"),
	/** Walks to Target without looking around, then disappears (Hide On Arrival) */
	LeaveTo UMETA(DisplayName = "Leave To"),
	/** Stops and stands (senses stay on) */
	StandStill UMETA(DisplayName = "Stand Still"),
	/** Switches the intelligence preset */
	SetIntelligence UMETA(DisplayName = "Set Intelligence")
};

/** Tells the stalker what to do: appear, walk a route, search, chase, leave... */
UCLASS(meta = (DisplayName = "Stalker Command"))
class HORRORTEMPLATE_API UDialogueAction_StalkerCommand : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	EHorrorStalkerCommand Command = EHorrorStalkerCommand::Activate;

	/** The stalker. Empty = the first stalker in the level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	TSoftObjectPtr<AStalkerCharacter> Stalker;

	/** Where: a Target Point (Appear At / Go To / Investigate / Search Area / Leave To), a Stalker Route (Follow Route) or a Hiding Spot (Check Hiding Spot) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	TSoftObjectPtr<AActor> Target;

	/** Go To */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	EStalkerPace Pace = EStalkerPace::Walk;

	/** Go To: sees and hears nothing on the way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bIgnorePlayer = false;

	/** Deactivate: also invisible, without collision */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bHide = true;

	/** Appear At: start its default behaviour right away */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bActivateAfterAppear = true;

	/** Follow Route: start from the closest point, else point 0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bStartAtNearest = true;

	/** Search Area */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker", meta = (ClampMin = 100, Units = "cm"))
	float SearchRadius = 800.0f;

	/** Search Area */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker", meta = (ClampMin = 1, Units = "s"))
	float SearchDuration = 20.0f;

	/** Check Hiding Spot: finds the player for sure if they are inside */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bKnowsPlayerInside = false;

	/** Leave To: disappears at the end */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	bool bHideOnArrival = true;

	/** Set Intelligence (the difficulty still shifts it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker")
	EStalkerIntelligence NewIntelligence = EStalkerIntelligence::Normal;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A script command for a non-hostile NPC (AHorrorNPC) */
UENUM(BlueprintType)
enum class EHorrorNPCCommand : uint8
{
	/** Walks to Target */
	GoTo UMETA(DisplayName = "Go To"),
	/** Walks the route in Target (an AStalkerRoute) */
	FollowRoute UMETA(DisplayName = "Follow Route"),
	/** Stops and stands */
	StandStill UMETA(DisplayName = "Stand Still"),
	/** Walks away to Target (Hide On Arrival = gone at the end) */
	LeaveTo UMETA(DisplayName = "Leave To"),
	/** Shows it at Target (its location and yaw) */
	AppearAt UMETA(DisplayName = "Appear At"),
	/** Shows it (Enable on) or hides it (off) */
	SetPresent UMETA(DisplayName = "Set Present"),
	/** Normal / Stare / Ignore */
	SetAttention UMETA(DisplayName = "Set Attention"),
	/** The body turns to Target */
	TurnToward UMETA(DisplayName = "Turn Toward"),
	/** Turns its back to the player */
	TurnAwayFromPlayer UMETA(DisplayName = "Turn Away From Player"),
	/** The head looks at Target */
	LookAt UMETA(DisplayName = "Look At"),
	/** Ends Turn Toward / Turn Away / Look At */
	ClearLook UMETA(DisplayName = "Clear Look"),
	/** Says Line (subtitle + voice) */
	SayLine UMETA(DisplayName = "Say Line"),
	/** Starts a conversation (it calls out to the player) */
	StartTalk UMETA(DisplayName = "Start Talk"),
	/** Can / can't be talked to (Enable) */
	SetTalkEnabled UMETA(DisplayName = "Set Talk Enabled"),
	/** Disappears the next moment the player doesn't see it */
	VanishWhenUnseen UMETA(DisplayName = "Vanish When Unseen"),
	/** Moves to Target the next moment neither it nor Target is in view */
	AppearWhenUnseen UMETA(DisplayName = "Appear When Unseen")
};

/** Tells an NPC what to do (walk, leave, stare, vanish when unseen...). Empty NPC = the Speaker, when it is an NPC */
UCLASS(meta = (DisplayName = "NPC Command"))
class HORRORTEMPLATE_API UDialogueAction_NPCCommand : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EHorrorNPCCommand Command = EHorrorNPCCommand::GoTo;

	/** The NPC. Empty = the one this dialogue is with */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TSoftObjectPtr<AHorrorNPC> NPC;

	/** A Target Point (Go To / Leave To / Appear At / Turn Toward / Look At / Appear When Unseen) or a Stalker Route (Follow Route) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TSoftObjectPtr<AActor> Target;

	/** Go To */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EStalkerPace Pace = EStalkerPace::Walk;

	/** Leave To */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	bool bHideOnArrival = true;

	/** Follow Route */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	bool bStartAtNearest = true;

	/** Set Present / Set Talk Enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	bool bEnable = true;

	/** Set Attention */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EHorrorNPCAttention NewAttention = EHorrorNPCAttention::Stare;

	/** Say Line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FHorrorNPCLine Line;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A script command for a door (ADoorActor) */
UENUM(BlueprintType)
enum class EHorrorDoorCommand : uint8
{
	Open,
	Close,
	/** Opens it part way (Open Alpha) */
	OpenTo UMETA(DisplayName = "Open To"),
	/** Slams it shut (Bolt After Slam: also bolts it) */
	Slam,
	/** Bolts it (AI and the player can't open it) */
	Bolt,
	/** Unbolts it */
	Unbolt,
	/** Rattles it as if someone tried it from the other side */
	Rattle
};

/** Opens, closes, slams, bolts a door */
UCLASS(meta = (DisplayName = "Door Command"))
class HORRORTEMPLATE_API UDialogueAction_DoorCommand : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	EHorrorDoorCommand Command = EHorrorDoorCommand::Open;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	TSoftObjectPtr<ADoorActor> Door;

	/** Open To: 0 closed .. 1 fully open */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 0, ClampMax = 1))
	float OpenAlpha = 0.3f;

	/** Open To: seconds of the swing (below 0 = the door's own speed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	float SwingTime = -1.0f;

	/** Slam */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bBoltAfterSlam = false;

	/** Bolt / Unbolt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bPlayBoltSound = true;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/**
 *  Shows or hides placed actors (a figure in the window, a moved chair, a note that wasn't there). Not saved: after a
 *  load the actors are as placed in the level, so use it for moments, or pair it with a story flag the level checks
 */
UCLASS(meta = (DisplayName = "Show / Hide Actors"))
class HORRORTEMPLATE_API UDialogueAction_SetActorsVisible : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Actors")
	TArray<TSoftObjectPtr<AActor>> Actors;

	/** On = show, off = hide */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Actors")
	bool bVisible = true;

	/** Collision follows visibility */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Actors")
	bool bAffectCollision = true;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A line of scene text over the screen for a while ("Chapter One", "02:13") - HUD Show / Hide Scene Text */
UCLASS(meta = (DisplayName = "Show Scene Text"))
class HORRORTEMPLATE_API UDialogueAction_ShowSceneText : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene", meta = (MultiLine = true))
	FText SceneText;

	/** Seconds it stays (then it fades out). 0 = until something hides it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scene", meta = (ClampMin = 0, Units = "s"))
	float ShowTime = 4.0f;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/**
 *  Time Skip ("you go to sleep... 02:13"): controls locked, fade to black, the Blackout Actions run (set the phone
 *  clock, move the player, trip the power...), Skip Text on black, fade back in, controls back. Same as the Time Skip node
 */
UCLASS(meta = (DisplayName = "Time Skip"))
class HORRORTEMPLATE_API UDialogueAction_TimeSkip : public UDialogueAction
{
	GENERATED_BODY()

public:

	/** Shown on black, e.g. "02:13". Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Skip")
	FText SkipText;

	/** Seconds of each fade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Skip", meta = (ClampMin = 0, Units = "s"))
	float SkipFadeTime = 1.5f;

	/** Seconds the text stays */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Skip", meta = (ClampMin = 0, Units = "s"))
	float SkipTextTime = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Skip")
	bool bLockControls = true;

	/** Run in order when the screen is fully black (Speaker = the same as this action's) */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Time Skip")
	TArray<TObjectPtr<UDialogueAction>> BlackoutActions;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;

private:

	UFUNCTION()
	void HandleBlackout();

	TWeakObjectPtr<APlayerController> SkipPlayerController;
	TWeakObjectPtr<AActor> SkipSpeaker;
};

/** Moves the player to a Target Point on the floor and turns the view to its yaw (e.g. waking up next to the bed) */
UCLASS(meta = (DisplayName = "Teleport Player"))
class HORRORTEMPLATE_API UDialogueAction_TeleportPlayer : public UDialogueAction
{
	GENERATED_BODY()

public:

	/** A Target Point on the floor; the player faces its yaw */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player")
	TSoftObjectPtr<AActor> Destination;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** Locks or unlocks the player's controls (USceneControlComponent), e.g. sitting in the car before the end */
UCLASS(meta = (DisplayName = "Lock Controls"))
class HORRORTEMPLATE_API UDialogueAction_LockControls : public UDialogueAction
{
	GENERATED_BODY()

public:

	/** On = lock what is ticked below, off = unlock everything */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls")
	bool bLock = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls", meta = (EditCondition = "bLock"))
	bool bLockMovement = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls", meta = (EditCondition = "bLock"))
	bool bLockLook = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls", meta = (EditCondition = "bLock"))
	bool bLockInteraction = true;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/**
 *  Ends the chapter (UHorrorGameFlowLibrary::EndChapter): controls locked, fade to black, the HUD's Chapter End
 *  screen with Title / Subtitle, the save deleted, back to the main menu
 */
UCLASS(meta = (DisplayName = "End Chapter"))
class HORRORTEMPLATE_API UDialogueAction_EndChapter : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	FText ChapterTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter", meta = (MultiLine = true))
	FText ChapterSubtitle;

	/** Seconds of the fade to black */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter", meta = (ClampMin = 0, Units = "s"))
	float FadeTime = 2.0f;

	/** Seconds the end screen stays before the main menu. Below 0 = stay (the HUD decides) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter", meta = (Units = "s"))
	float HoldTime = 7.0f;

	/** Delete the playthrough's saves, so Continue doesn't drop the player back before the ending */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter")
	bool bDeleteSave = true;

	virtual FText GetDescription_Implementation() const override;

protected:
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

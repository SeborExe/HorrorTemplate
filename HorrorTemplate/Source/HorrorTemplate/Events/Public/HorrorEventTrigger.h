// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "SaveKitSaveable.h"
#include "JumpscareActor.h"
#include "MonologueTypes.h"
#include "Engine/TimerHandle.h"
#include "HorrorEventTrigger.generated.h"

class UBoxComponent;
class UCameraShakeBase;
class USceneComponent;
class USoundBase;
class UHorrorPhoneContact;
class UDialogueAsset;
class UDialogueAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEventTriggeredSignature, AActor*, InstigatorActor);

/**
 *  General-purpose scripted event, independent of quests: walk into the box (or call Trigger Event)
 *  and something happens - a sound down the hall, a door slam, lights flickering, a scare.
 *
 *  Conditions (same as AJumpscareActor): story flags (RequiredStoryTags / BlockedByStoryTags),
 *  a gaze rule (WatchRule, tested at FocusPoint and the actor's own meshes), a delay, once (saved)
 *  or repeatable with a cooldown.
 *
 *  Built-in reactions, all optional: grant / remove story flags, a sound (2D or 3D at FocusPoint),
 *  a camera shake, a fear spike, a forced look at FocusPoint, trigger listed jumpscares, a monologue
 *  (the player character says something - an asset or one line typed here), a phone conversation
 *  (a contact starts writing: PhoneContact + PhoneConversation), a phone call (PhoneCallContact + PhoneCallConversation),
 *  and a list of Actions - the same story actions as in dialogue options (quests, story tags, phone time, power,
 *  stalker / NPC / door commands, show / hide actors, scene text, end of the chapter; StoryWorldActions.h).
 *
 *  Trigger On Story Tags: fires by itself as soon as Required Story Tags are all set and none of Blocked By Story Tags
 *  (no tags = when the level starts), so a quest step that grants a tag on enter can drive the level. Not while a save
 *  is loading; a once-only trigger that fired is saved and stays fired.
 *  Anything else: the "Event Triggered" Blueprint event in a subclass, or bind On Triggered from
 *  the Level Blueprint (select the placed trigger, right click in the Level Blueprint).
 *  Also reports the quest event Event.Trigger.Fired with TriggerTag as context.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AHorrorEventTrigger : public AActor, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	AHorrorEventTrigger();

	/** Fires the event (after the gaze rule and delay) if CanTrigger allows it. InstigatorActor may be null */
	UFUNCTION(BlueprintCallable, Category = "Event Trigger")
	void TriggerEvent(AActor* InstigatorActor = nullptr);

	/** True when it may fire now: not used up, not cooling down, story flags satisfied */
	UFUNCTION(BlueprintPure, Category = "Event Trigger")
	bool CanTrigger() const;

	/** Required Story Tags all set and none of Blocked By Story Tags (true when both are empty) */
	UFUNCTION(BlueprintPure, Category = "Event Trigger")
	bool AreStoryTagsMet() const;

	/** Lets a once-only event fire again */
	UFUNCTION(BlueprintCallable, Category = "Event Trigger")
	void ResetEvent();

	/** Stops waiting for the gaze condition */
	UFUNCTION(BlueprintCallable, Category = "Event Trigger")
	void CancelPendingEvent();

	UFUNCTION(BlueprintPure, Category = "Event Trigger")
	bool IsEventPending() const { return bPending; }

	UFUNCTION(BlueprintPure, Category = "Event Trigger")
	bool HasFired() const { return bHasFired; }

	/** Fires when the event happens, with the player pawn (or the Trigger Event caller's instigator) */
	UPROPERTY(BlueprintAssignable, Category = "Event Trigger")
	FEventTriggeredSignature OnTriggered;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** Player pawns entering this box fire the event (when bTriggerOnOverlap) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Trigger;

	/** Where it happens: 3D sound, forced look and the gaze rule use this point. Move it, e.g. to the end of the hall */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> FocusPoint;

	// --- trigger

	/** Fire when the player walks into the Trigger box. Off = only Trigger Event starts it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	bool bTriggerOnOverlap = true;

	/**
	 *  Fire by itself as soon as Required Story Tags are all set and none of Blocked By Story Tags is (checked 4 times
	 *  a second, not while a save loads). No tags = when the level starts. The Watch Rule still applies. A repeatable
	 *  trigger fires each time the tags become set again
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	bool bTriggerOnStoryTags = false;

	/** Fire only once (saved). Off = repeatable after RetriggerCooldown */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	bool bTriggerOnce = true;

	/** Seconds before a repeatable event can fire again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger", meta = (ClampMin = 0, Units = "s", EditCondition = "!bTriggerOnce"))
	float RetriggerCooldown = 2.0f;

	/** Story flags (quest granted tags) that must all be set. Empty = no requirement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	FGameplayTagContainer RequiredStoryTags;

	/** Story flags that block the event when any is set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	FGameplayTagContainer BlockedByStoryTags;

	/**
	 *  Gaze condition, tested at FocusPoint (and the actor's own meshes, if any). When not met,
	 *  the event waits: while the player stays in the box, or until Cancel Pending Event (Blueprint call)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	EJumpscareWatchRule WatchRule = EJumpscareWatchRule::Always;

	/** Degrees from the screen centre that count as looking at FocusPoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger", meta = (ClampMin = 1, ClampMax = 60, Units = "Degrees", EditCondition = "WatchRule != EJumpscareWatchRule::Always"))
	float WatchLookAngle = 15.0f;

	/** Seconds between the trigger (and gaze rule) and the reactions. 0 = at once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger", meta = (ClampMin = 0, Units = "s"))
	float TriggerDelay = 0.0f;

	/** Context tag of the quest event Event.Trigger.Fired, e.g. Trigger.Hall.Knock */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Trigger")
	FGameplayTag TriggerTag;

	// --- reactions

	/** Story flags granted when it fires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	FGameplayTagContainer StoryTagsToGrant;

	/** Story flags removed when it fires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	FGameplayTagContainer StoryTagsToRemove;

	/** Sound to play. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0))
	float SoundVolume = 1.0f;

	/** Play the sound at FocusPoint (3D, the sound's attenuation) instead of 2D */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	bool bSoundAtFocusPoint = true;

	/** Camera shake. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TSubclassOf<UCameraShakeBase> CameraShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0))
	float ShakeScale = 0.5f;

	/** Fear spike on the player. 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0, ClampMax = 1))
	float FearAmount = 0.0f;

	/** Turn the player's view to FocusPoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	bool bForceLook = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0, Units = "s", EditCondition = "bForceLook"))
	float LookTurnTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0, Units = "s", EditCondition = "bForceLook"))
	float LookHoldTime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (EditCondition = "bForceLook"))
	bool bLockMovement = true;

	/** Jumpscares to trigger (each still checks its own conditions) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TArray<TObjectPtr<AJumpscareActor>> Jumpscares;

	/** The player character says something (an asset, or one line typed here). Empty = nothing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	FMonologueComment Monologue;

	/** Queue: after whatever is being said; Interrupt: at once; If Silent: only when nothing is said */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	EMonologuePlayMode MonologueMode = EMonologuePlayMode::Queue;

	/** A contact who starts writing on the phone (with Phone Conversation). Empty = nothing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TObjectPtr<UHorrorPhoneContact> PhoneContact;

	/** The text conversation (DLG_SMS_*) the Phone Contact starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TObjectPtr<UDialogueAsset> PhoneConversation;

	/** A conversation still running with the Phone Contact starts over. Off = it is left alone (a repeatable trigger does not restart it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	bool bPhoneConversationRestarts = false;

	/** A contact who calls the player (with Phone Call Conversation). Empty = nothing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TObjectPtr<UHorrorPhoneContact> PhoneCallContact;

	/** The spoken call (DLG_Call_*). Refused while another call rings or runs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	TObjectPtr<UDialogueAsset> PhoneCallConversation;

	/** Seconds the call rings before it counts as missed. 0 = until answered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions", meta = (ClampMin = 0, Units = "s"))
	float PhoneCallRingTime = 20.0f;

	/** The player may decline the call (RMB) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event Trigger|Reactions")
	bool bPhoneCallCanDecline = true;

	/**
	 *  Story actions run in order after the reactions above (Speaker = this trigger): Start Quest, Grant Story Tags,
	 *  Set Phone Time, Power, Stalker Command, NPC Command, Door Command, Show / Hide Actors, Show Scene Text, End Chapter...
	 */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Event Trigger|Reactions")
	TArray<TObjectPtr<UDialogueAction>> Actions;

	// --- state

	/** Set when it has fired. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Event Trigger")
	bool bHasFired = false;

	/** Fired, but the reactions wait for Trigger Delay. Saved: a game saved in between runs them after the load */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Event Trigger")
	bool bReactionsPending = false;

	/** The event happened: put custom reactions here (door slam, lights, animation). InstigatorActor may be null */
	UFUNCTION(BlueprintImplementableEvent, Category = "Event Trigger", meta = (DisplayName = "Event Triggered"))
	void BP_OnEventTriggered(AActor* InstigatorActor);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Runs the reactions, after TriggerDelay */
	virtual void RunReactions();

private:

	UFUNCTION()
	void HandleTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Fires now when the gaze rule allows, otherwise waits */
	void TryTrigger(AActor* InstigatorActor, bool bFromOverlap);

	/** Marks it fired and starts the delay */
	void FireEvent(AActor* InstigatorActor);

	bool IsWatchRuleMet() const;
	void CheckPending();

	/** Trigger overlaps from bHasFired (BeginPlay, load, reset) */
	void ApplyRestingState();

	/** Trigger On Story Tags: starts / stops the check timer */
	void UpdateStoryTagWatch();

	/** Trigger On Story Tags: fires when the tags just became met */
	void CheckStoryTags();

	/** Runs the reactions now, or after Trigger Delay */
	void ScheduleReactions();

	FTimerHandle StoryTagTimer;
	bool bStoryTagsWereMet = false;

	TWeakObjectPtr<AActor> PendingInstigator;
	FTimerHandle DelayTimer;
	FTimerHandle PendingTimer;
	double LastFireTime = -1.0;
	bool bPending = false;
	bool bPendingFromOverlap = false;
};

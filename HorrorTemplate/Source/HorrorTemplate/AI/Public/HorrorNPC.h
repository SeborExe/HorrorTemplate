// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "InteractableInterface.h"
#include "SaveKitSaveable.h"
#include "HorrorNPCTypes.h"
#include "HorrorNPC.generated.h"

class AHorrorNPCController;
class AStalkerRoute;
class UAudioComponent;
class UDialogueAsset;
class UDialogueComponent;
class UWatchableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHorrorNPCEventSignature);

/**
 *  A non-hostile scripted character (a neighbour, a stranger at the door, a cashier): walks where the story
 *  sends it, reacts to the player, talks through the game's dialogue system, and can turn creepy on cue.
 *  The brain is AHorrorNPCController (set automatically); this actor holds the settings and the script API.
 *
 *   - Script commands: Go To, Follow Route (an AStalkerRoute: stops, glances around, randomness), Stand Still,
 *     Leave To (+ hide at the end), Appear At, Set Present, Turn Toward / Turn Away From Player, Look At,
 *     Clear Script Look. Arrived / Route Finished fire for scripts waiting on them.
 *   - Attention (Normal / Stare / Ignore): Normal = when the player comes within NoticeDistance (and in line
 *     of sight) it glances at them for a few random seconds, looks away, glances again; if they are far to its
 *     side while it stands, the whole body turns. Stare = head (and body while standing) always on the player.
 *     Ignore = no reaction at all.
 *   - Head: GetHeadLookTarget feeds UHorrorNPCAnimInstance (a Look At node in the Animation Blueprint).
 *   - Barks: NoticeBarks when the player comes near (by chance), StareBarks when the player looks straight at
 *     it for StareBarkTime. A subtitle with NPCName (the player's monologue line, IfSilent) and the voice in 3D
 *     from its head. BarkCooldown between any two. Say Line plays one from a script.
 *   - Talk: E on it ("Talk", when Talk Enabled) -> it stops and faces the player, the conversation starts
 *     (UHorrorConversationComponent) with the first entry of Dialogues that fits (story flags, first talk
 *     only), else the Dialogue component's own asset. After it: Talk Count + 1, Event.NPC.Talked (context
 *     NPCTag) to quests, Talk Ended, and it goes on with what it was doing. Start Talk starts one from a script.
 *   - Creepy hooks: Vanish When Unseen, Appear When Unseen (a place out of view), Cancel Unseen Action; with the
 *     Watchable component (also usable for its own events and quest objectives).
 *   - Saved (SaveKit): transform, shown / hidden, state, route + point, Go To / Leave To target, attention,
 *     talk enabled, talk count, a pending unseen action.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AHorrorNPC : public ACharacter, public IInteractableInterface, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	AHorrorNPC();

	// ---------- script commands

	/** Walks to Location (Arrived at the end, also when there is no way there) */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void GoTo(FVector Location, EStalkerPace Pace = EStalkerPace::Walk);

	/** Walks a route from its nearest point (or the first). Once routes end with Route Finished */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void FollowRoute(AStalkerRoute* Route, bool bStartAtNearest = true);

	/** Stops and stands where it is */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void StandStill();

	/** Walks away to Location; bHideOnArrival = gone at the end (Arrived fires either way) */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void LeaveTo(FVector Location, bool bHideOnArrival = true);

	/** Shows it at Location facing Rotation's yaw, standing */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void AppearAt(FVector Location, FRotator Rotation);

	/** Shows / hides it (hidden = no collision, no reactions, can't be talked to) */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void SetPresent(bool bPresent);

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsPresent() const { return !IsHidden(); }

	UFUNCTION(BlueprintCallable, Category = "NPC")
	void SetAttention(EHorrorNPCAttention NewAttention);

	UFUNCTION(BlueprintPure, Category = "NPC")
	EHorrorNPCAttention GetAttention() const { return Attention; }

	/** While standing, the body turns to Location (until another command or Clear Script Look) */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void TurnToward(FVector Location);

	/** Turns its back to the player (where the player is now). Pair with Attention = Ignore */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void TurnAwayFromPlayer();

	/** The head looks at Location (until Clear Script Look), whatever the attention says */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void LookAt(FVector Location);

	/** Ends Turn Toward / Turn Away From Player / Look At */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void ClearScriptLook();

	/** Says a line now (subtitle with its name + 3D voice), unless the player character is speaking. False = skipped */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	bool SayLine(const FHorrorNPCLine& Line);

	/** Starts a conversation from a script (e.g. it calls out to the player). False: can't talk now */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	bool StartTalk();

	UFUNCTION(BlueprintCallable, Category = "NPC")
	void SetTalkEnabled(bool bEnabled);

	/** The next moment the player doesn't see it, it disappears (Vanished) */
	UFUNCTION(BlueprintCallable, Category = "NPC|Unseen")
	void VanishWhenUnseen();

	/** The next moment neither it nor Location is in view, it moves there (shown, standing; Appeared) */
	UFUNCTION(BlueprintCallable, Category = "NPC|Unseen")
	void AppearWhenUnseen(FVector Location, FRotator Rotation);

	UFUNCTION(BlueprintCallable, Category = "NPC|Unseen")
	void CancelUnseenAction();

	// ---------- queries

	UFUNCTION(BlueprintPure, Category = "NPC")
	EHorrorNPCState GetNPCState() const;

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsTalking() const { return bTalking; }

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsTalkEnabled() const { return bTalkEnabled; }

	/** Finished talks with the player (saved) */
	UFUNCTION(BlueprintPure, Category = "NPC")
	int32 GetTalkCount() const { return TalkCount; }

	/** The player is within NoticeDistance and in line of sight (updated 10 times a second) */
	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsPlayerNear() const { return bPlayerNear; }

	/** On the player's screen right now (Watchable component) */
	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsSeenByPlayer() const;

	/** Where the head should look (world), false = straight ahead. Read by UHorrorNPCAnimInstance */
	bool GetHeadLookTarget(FVector& OutLocation) const;

	UFUNCTION(BlueprintPure, Category = "NPC")
	AHorrorNPCController* GetNPCController() const;

	UDialogueComponent* GetDialogue() const { return Dialogue; }
	UWatchableComponent* GetWatchable() const { return Watchable; }

	// ---------- events for scripts

	/** Go To / Leave To ended (also when the place couldn't be reached) */
	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FHorrorNPCEventSignature OnArrived;

	/** A Once route reached its last point */
	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FHorrorNPCEventSignature OnRouteFinished;

	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FHorrorNPCEventSignature OnTalkEnded;

	UPROPERTY(BlueprintAssignable, Category = "NPC")
	FHorrorNPCEventSignature OnVanished;

	// ---------- settings

	/** Identifies it to quests: context of Event.NPC.Talked, e.g. NPC.Neighbour. Empty = only Event.NPC.Talked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FGameplayTag NPCTag;

	/** Name on its barks' subtitles; also the dialogue's Speaker Name when that is empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FText NPCName;

	/** Route walked from the start. Empty = stands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Start")
	TObjectPtr<AStalkerRoute> StartRoute;

	/** Shown from the start; off = hidden until Appear At / Set Present / Appear When Unseen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Start")
	bool bStartPresent = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkSpeed = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float HurrySpeed = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float RunSpeed = 420.0f;

	/** Opens closed (not locked, not bolted) doors on its way. Off = a closed door stops it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Movement")
	bool bOpensDoors = true;

	/** How it reacts to the player. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "NPC|Attention")
	EHorrorNPCAttention Attention = EHorrorNPCAttention::Normal;

	/** Normal: the player closer than this (and in line of sight) gets noticed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention", meta = (ClampMin = 0, Units = "cm"))
	float NoticeDistance = 450.0f;

	/** Normal: one glance at the player lasts between X and Y seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention")
	FVector2D LookAtPlayerTime = FVector2D(2.0, 5.0);

	/** Normal: then it looks away for between X and Y seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention")
	FVector2D LookAwayTime = FVector2D(1.5, 4.0);

	/** Normal, standing: the player more than this far to its side during a glance turns the whole body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float BodyTurnAngle = 60.0f;

	/** The head turns at most this far from the body; beyond it the head looks ahead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float HeadLookMaxAngle = 75.0f;

	/** Stare: the body turns to the player too (while standing) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Attention")
	bool bStareTurnsBody = true;

	/** Said (by chance) when the player comes within NoticeDistance. One picked at random */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Barks")
	TArray<FHorrorNPCLine> NoticeBarks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Barks", meta = (ClampMin = 0, ClampMax = 1))
	float NoticeBarkChance = 0.5f;

	/** Said when the player looks straight at it from within NoticeDistance for StareBarkTime. One picked at random */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Barks")
	TArray<FHorrorNPCLine> StareBarks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Barks", meta = (ClampMin = 0, Units = "s"))
	float StareBarkTime = 3.0f;

	/** Seconds between two barks of this NPC */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Barks", meta = (ClampMin = 0, Units = "s"))
	float BarkCooldown = 20.0f;

	/** E on it starts a conversation. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "NPC|Talk")
	bool bTalkEnabled = true;

	/** Prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Talk")
	FText TalkText;

	/** Dialogues by story state, checked top to bottom; none fits = the Dialogue component's Dialogue */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Talk")
	TArray<FHorrorNPCDialogue> Dialogues;

	/** How long the player must be out of view (and not look at it) before an unseen action happens */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Unseen", meta = (ClampMin = 0, Units = "s"))
	float UnseenDelay = 0.3f;

	/** Stencil value for the outline while focused (same as interactive objects) */
	UPROPERTY(EditAnywhere, Category = "NPC|Talk", meta = (ClampMin = 0, ClampMax = 255))
	int32 HighlightStencilValue = 1;

	// IInteractableInterface
	virtual void OnInteract_Implementation(APlayerController* InteractingController) override;
	virtual void SetInteractionHighlight_Implementation(bool bHighlighted) override;
	virtual FText GetInteractionText_Implementation() const override;

	/** The interaction trace focuses it only when this is true (present, talk enabled, not talking) */
	bool CanTalkNow() const;

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;
	virtual void OnPreSave_Implementation() override;
	virtual void OnPostRestore_Implementation() override;

	// from the controller
	void NotifyArrived();
	void NotifyRouteFinished();
	void NotifyDoorBlocked(AActor* Door);

	/** A load restored the state before the controller possessed it */
	bool ConsumePendingRestore();
	const FHorrorNPCSaveState& GetSaveState() const { return SaveState; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UDialogueComponent> Dialogue;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UWatchableComponent> Watchable;

	UPROPERTY(SaveGame)
	FHorrorNPCSaveState SaveState;

	UPROPERTY(SaveGame)
	int32 TalkCount = 0;

	UPROPERTY(SaveGame)
	EHorrorNPCUnseenAction UnseenAction = EHorrorNPCUnseenAction::None;

	UPROPERTY(SaveGame)
	FVector UnseenLocation = FVector::ZeroVector;

	UPROPERTY(SaveGame)
	FRotator UnseenRotation = FRotator::ZeroRotator;

	// ---------- Blueprint events

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Arrived"))
	void BP_OnArrived();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Route Finished"))
	void BP_OnRouteFinished();

	/** The player came within NoticeDistance (in line of sight) */
	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Player Noticed"))
	void BP_OnPlayerNoticed();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Talk Started"))
	void BP_OnTalkStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Talk Ended"))
	void BP_OnTalkEnded();

	/** A bark started (for a gesture animation later) */
	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Barked"))
	void BP_OnBarked(const FHorrorNPCLine& SaidLine);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Vanished"))
	void BP_OnVanished();

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Appeared"))
	void BP_OnAppeared();

	/** A locked or bolted door stopped it (the move ends as if it arrived) */
	UFUNCTION(BlueprintImplementableEvent, Category = "NPC", meta = (DisplayName = "Door Blocked"))
	void BP_OnDoorBlocked(AActor* Door);

private:

	UFUNCTION()
	void HandleConversationEnded(UDialogueComponent* EndedSpeaker);

	/** Player, line of sight, glances, body turning, barks, unseen actions - 10 times a second */
	void UpdateAttention(float DeltaSeconds);

	/** Unseen action: due when the player hasn't seen it for UnseenDelay */
	void UpdateUnseenAction(float DeltaSeconds);

	/** Picks the dialogue for this talk */
	UDialogueAsset* PickDialogue() const;

	/** One random line of Lines that isn't the last bark (cooldown checked here) */
	bool TryBark(const TArray<FHorrorNPCLine>& Lines);

	bool HasLineOfSightTo(const APawn* PlayerPawn) const;

	void StopVoice();

	void ApplyMovementDefaults();

	/** The Dialogue component's own asset (Dialogues entries replace it for a talk) */
	UPROPERTY(Transient)
	TObjectPtr<UDialogueAsset> DefaultDialogue;

	TWeakObjectPtr<UAudioComponent> VoiceComponent;

	// attention
	float AttentionTimer = 0.0f;
	bool bPlayerNear = false;
	bool bLookingAtPlayer = false;
	bool bBodyTurnedToPlayer = false;
	float GlanceTimer = 0.0f;
	bool bStareBarkDone = false;
	float LastBarkTime = -1000.0f;
	FString LastBarkText;
	float UnseenTimer = 0.0f;

	// script look
	bool bScriptFacing = false;
	FVector ScriptFacePoint = FVector::ZeroVector;
	bool bScriptHeadLook = false;
	FVector ScriptHeadPoint = FVector::ZeroVector;

	bool bTalking = false;
	bool bPendingRestore = false;
};

// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "QuestSystemTypes.h"
#include "QuestManagerComponent.generated.h"

class UQuestDatabase;
class UQuestDefinition;
class UQuestManagerComponent;
struct FQuestStep;
struct FQuestInstanceArray;

// ---------------------------------------------------------------------------------------------------------------------
// Replicated runtime state
// ---------------------------------------------------------------------------------------------------------------------

/** Runtime state of one quest. Replicated with a fast array so only changed quests are sent. */
USTRUCT()
struct QUESTSYSTEM_API FQuestInstance : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UQuestDefinition> Definition = nullptr;

	UPROPERTY()
	FGameplayTag QuestTag;

	UPROPERTY()
	EQuestStatus Status = EQuestStatus::Inactive;

	/** Index into UQuestDefinition::Steps. */
	UPROPERTY()
	int32 StepIndex = INDEX_NONE;

	/** Progress of the current step's objectives, same order as FQuestStep::Objectives. */
	UPROPERTY()
	TArray<FQuestObjectiveState> Objectives;

	/** Progress of the current step's branch conditions, same order as FQuestStep::Branches. */
	UPROPERTY()
	TArray<FQuestObjectiveState> BranchStates;

	const FQuestStep* GetCurrentStep() const;

	// Fast array client callbacks
	void PreReplicatedRemove(const FQuestInstanceArray& InArraySerializer);
	void PostReplicatedAdd(const FQuestInstanceArray& InArraySerializer);
	void PostReplicatedChange(const FQuestInstanceArray& InArraySerializer);

	// Client-side cache of the last received state, used to turn replication into the same delegates the server fires.
	EQuestStatus LastStatus = EQuestStatus::Inactive;
	int32 LastStepIndex = INDEX_NONE;
	TArray<FQuestObjectiveState> LastObjectives;
};

USTRUCT()
struct QUESTSYSTEM_API FQuestInstanceArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FQuestInstance> Items;

	/** Not replicated; set by the owning component. */
	UQuestManagerComponent* Owner = nullptr;

	/** Client: called once after a batch of item callbacks; fires the queued delegates. */
	void PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& Parameters);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FQuestInstance, FQuestInstanceArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FQuestInstanceArray> : public TStructOpsTypeTraitsBase2<FQuestInstanceArray>
{
	enum
	{
		WithNetDeltaSerializer = true,
	};
};

// ---------------------------------------------------------------------------------------------------------------------
// Delegates
// ---------------------------------------------------------------------------------------------------------------------

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestTagSignature, FGameplayTag, QuestTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQuestStepSignature, FGameplayTag, QuestTag, FGameplayTag, StepTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FQuestBranchSignature, FGameplayTag, QuestTag, FGameplayTag, StepTag, FText, BranchLabel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FQuestObjectiveProgressSignature, FGameplayTag, QuestTag, FGameplayTag, ObjectiveTag, int32, CurrentCount, int32, TargetCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQuestObjectiveCompletedSignature, FGameplayTag, QuestTag, FGameplayTag, ObjectiveTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestGrantedTagSignature, FGameplayTag, Tag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FQuestSimpleSignature);

/** Internal: a delegate call waiting until the current operation has finished. */
struct FQuestPendingNotification
{
	enum class EType : uint8
	{
		Started,
		StepChanged,
		BranchTaken,
		ObjectiveProgress,
		ObjectiveCompleted,
		Completed,
		Failed,
		Abandoned,
		Updated,
		TagGranted,
		TagRemoved,
		TrackedChanged,
		Loaded,
		SaveRequested
	};

	EType Type = EType::Updated;
	FGameplayTag Tag;
	FGameplayTag SubTag;
	int32 ValueA = 0;
	int32 ValueB = 0;
	FText Text;
};

// ---------------------------------------------------------------------------------------------------------------------
// Component
// ---------------------------------------------------------------------------------------------------------------------

/**
 * Owns quest progress and granted tags ("facts") for one quest log.
 *
 * Put it on the GameState (shared log), PlayerState or PlayerController (per-player log) and set the matching
 * Manager Location in Project Settings > Game > Quest System.
 *
 * All state changes are server-only; clients receive the state through replication and get the same delegates.
 * Delegates are fired after an operation has fully settled, so handlers may safely call back into the component.
 */
UCLASS(ClassGroup = (Quest), meta = (BlueprintSpawnableComponent), Blueprintable, BlueprintType)
class QUESTSYSTEM_API UQuestManagerComponent : public UActorComponent
{
	GENERATED_BODY()

	friend struct FQuestInstance;
	friend struct FQuestInstanceArray;
	friend struct FQuestManagerScope;

public:
	UQuestManagerComponent();

	// --- Configuration ------------------------------------------------------------------------------------------------

	/** Uses this database instead of the one from Project Settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UQuestDatabase> DatabaseOverride;

	/**
	 * Run auto-start quests and passive objectives one tick after BeginPlay. Turn off if a save is loaded later than
	 * that and call RefreshQuests (or ImportSaveData, which refreshes) when ready.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bEvaluateOnBeginPlay = true;

	/** Tags granted on BeginPlay (server). Handy for mode flags such as Mode.Demo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest")
	FGameplayTagContainer InitialGrantedTags;

	// --- Quest flow (server) ------------------------------------------------------------------------------------------

	/** Starts the quest if its requirements are met (or bIgnoreRequirements). Returns true on success. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool StartQuest(UQuestDefinition* Quest, bool bIgnoreRequirements = false);

	/** Same as StartQuest, looks the quest up in the database. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest", meta = (GameplayTagFilter = "Quest"))
	bool StartQuestByTag(FGameplayTag QuestTag, bool bIgnoreRequirements = false);

	/**
	 * Main entry point: something happened in the game. Progresses every matching objective of every active quest.
	 * Returns true if anything progressed.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest", meta = (AutoCreateRefTerm = "ContextTags"))
	bool ReportEvent(FGameplayTag EventTag, const FGameplayTagContainer& ContextTags, int32 Amount = 1);

	/** ReportEvent with a full event struct. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool ReportEventStruct(const FQuestEvent& Event);

	/** Force-completes an objective of the current step. Empty QuestTag = every active quest that has this objective now. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool CompleteObjective(FGameplayTag QuestTag, FGameplayTag ObjectiveTag);

	/** Leaves the current step through its Success pin regardless of objectives (skip button, cheats). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool CompleteCurrentStep(FGameplayTag QuestTag);

	/** Jumps an active quest to the step with this StepTag. Its objectives restart from zero; tags already granted stay. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool SetQuestStep(FGameplayTag QuestTag, FGameplayTag StepTag);

	/** Same as SetQuestStep, by index into UQuestDefinition::Steps (debugging). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Debug")
	bool SetQuestStepByIndex(FGameplayTag QuestTag, int32 StepIndex);

	/** Completes an active quest immediately (completion tags are granted). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool CompleteQuest(FGameplayTag QuestTag);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool FailQuest(FGameplayTag QuestTag);

	/** Fails silently (no fail tags) if the definition allows abandoning. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool AbandonQuest(FGameplayTag QuestTag);

	/** Forgets the quest entirely, as if it was never started. Optionally removes its QuestTag from granted tags. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	bool ResetQuest(FGameplayTag QuestTag, bool bRemoveGrantedQuestTag = true);

	/** Re-checks auto-start quests, fail tags and passive objectives. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest")
	void RefreshQuests();

	// --- Granted tags (server) ----------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Tags")
	void GrantTag(FGameplayTag Tag);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Tags")
	void GrantTags(const FGameplayTagContainer& Tags);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Tags")
	void RemoveTag(FGameplayTag Tag);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Tags")
	void RemoveTags(const FGameplayTagContainer& Tags);

	// --- Tracking -----------------------------------------------------------------------------------------------------

	/** Which quest the HUD follows. Works locally on clients too (UI-only state). Empty tag = none. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void SetTrackedQuest(FGameplayTag QuestTag);

	UFUNCTION(BlueprintPure, Category = "Quest")
	FGameplayTag GetTrackedQuest() const { return TrackedQuestTag; }

	// --- Queries (server and clients) ---------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Quest|Tags")
	bool HasGrantedTag(FGameplayTag Tag) const { return GrantedTags.HasTagExact(Tag); }

	UFUNCTION(BlueprintPure, Category = "Quest|Tags")
	bool HasAllGrantedTags(const FGameplayTagContainer& Tags) const { return GrantedTags.HasAllExact(Tags); }

	UFUNCTION(BlueprintPure, Category = "Quest|Tags")
	bool HasAnyGrantedTags(const FGameplayTagContainer& Tags) const { return GrantedTags.HasAnyExact(Tags); }

	UFUNCTION(BlueprintPure, Category = "Quest|Tags", meta = (DisplayName = "Get Granted Tags"))
	FGameplayTagContainer GetGrantedTagsCopy() const { return GrantedTags; }

	const FGameplayTagContainer& GetGrantedTags() const { return GrantedTags; }

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool CanStartQuest(const UQuestDefinition* Quest) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	EQuestStatus GetQuestStatus(FGameplayTag QuestTag) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestActive(FGameplayTag QuestTag) const { return GetQuestStatus(QuestTag) == EQuestStatus::Active; }

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestCompleted(FGameplayTag QuestTag) const { return GetQuestStatus(QuestTag) == EQuestStatus::Completed; }

	/** StepTag of the quest's current step (empty if the step has none or the quest is not running). */
	UFUNCTION(BlueprintPure, Category = "Quest")
	FGameplayTag GetCurrentStepTag(FGameplayTag QuestTag) const;

	/** True if the quest is active and its current step has this StepTag. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestAtStep(FGameplayTag QuestTag, FGameplayTag StepTag) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FGameplayTag> GetQuestTagsWithStatus(EQuestStatus Status) const;

	/** Everything the UI needs about one quest. Returns false if the quest is unknown. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	bool GetQuestView(FGameplayTag QuestTag, FQuestView& OutView) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	TArray<FQuestView> GetQuestViews(EQuestStatus Status = EQuestStatus::Active) const;

	/** Objective tags currently accepting events (all active quests, or only the tracked one). For markers and hints. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	FGameplayTagContainer GetActiveObjectiveTags(bool bTrackedQuestOnly = false) const;

	/** Step tags of the current steps of active quests. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	FGameplayTagContainer GetActiveStepTags(bool bTrackedQuestOnly = false) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsObjectiveActive(FGameplayTag ObjectiveTag, bool bTrackedQuestOnly = false) const;

	UFUNCTION(BlueprintPure, Category = "Quest")
	UQuestDatabase* GetDatabase() const;

	/** Definition of a quest this manager knows about, falling back to the database. */
	UFUNCTION(BlueprintPure, Category = "Quest")
	UQuestDefinition* FindQuestDefinition(FGameplayTag QuestTag) const;

	// --- Save / load --------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintPure, Category = "Quest|Save")
	FQuestSaveData ExportSaveData() const;

	/** Replaces the whole state (server). Quests missing from the database are skipped with a warning. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest|Save")
	void ImportSaveData(const FQuestSaveData& Data);

	/** Writes or reads the state through any archive (for FArchive-based save systems). */
	void SerializeQuestState(FArchive& Ar);

	// --- Debug --------------------------------------------------------------------------------------------------------

	/** Multi-line description of the whole state (also printed by the Quest.Dump console command). */
	UFUNCTION(BlueprintCallable, Category = "Quest|Debug")
	FString GetDebugString() const;

	// --- Events (fired on server and clients) -------------------------------------------------------------------------

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnQuestStarted;

	/** The quest entered a step (also when going back to an earlier one). */
	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestStepSignature OnQuestStepChanged;

	/** A branch (e.g. "Fail") was taken out of a step. Server only; clients see the resulting OnQuestStepChanged. */
	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestBranchSignature OnQuestBranchTaken;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestObjectiveProgressSignature OnObjectiveProgress;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestObjectiveCompletedSignature OnObjectiveCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnQuestCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnQuestFailed;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnQuestAbandoned;

	/** Anything about this quest changed (refresh its UI entry). Fired once per quest per operation. */
	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnQuestUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestGrantedTagSignature OnTagGranted;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestGrantedTagSignature OnTagRemoved;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestTagSignature OnTrackedQuestChanged;

	/** Fired once at the end of every operation that changed anything. Simplest hook for UI refresh / markers. */
	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestSimpleSignature OnQuestDataChanged;

	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestSimpleSignature OnQuestsLoaded;

	/**
	 * A step with bAutoSave was finished. Server only, fired once per operation after everything else (the state is
	 * final; with several such steps in one operation, the last one is reported). Bind it to the game's save system.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Quest|Events")
	FQuestStepSignature OnSaveRequested;

protected:
	virtual void PostInitProperties() override;
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_GrantedTags(const FGameplayTagContainer& OldTags);

	UFUNCTION()
	void OnRep_TrackedQuest(FGameplayTag OldTrackedQuest);

	UPROPERTY(Replicated)
	FQuestInstanceArray QuestInstances;

	UPROPERTY(ReplicatedUsing = OnRep_GrantedTags, VisibleInstanceOnly, Category = "Quest|Debug")
	FGameplayTagContainer GrantedTags;

	UPROPERTY(ReplicatedUsing = OnRep_TrackedQuest, VisibleInstanceOnly, Category = "Quest|Debug")
	FGameplayTag TrackedQuestTag;

private:
	bool CheckAuthority(const TCHAR* Context) const;
	bool IsVerbose() const;

	int32 FindInstanceIndex(const FGameplayTag& QuestTag) const;
	const FQuestInstance* FindInstance(const FGameplayTag& QuestTag) const;
	TArray<FGameplayTag> GetActiveQuestTagsInternal() const;

	// Core flow. All take an index into QuestInstances.Items and never keep references across calls that can add items.
	bool StartQuestInternal(UQuestDefinition* Quest);
	void ApplyTransition(int32 InstanceIndex, const FQuestTransition& Transition);
	void EnterStep(int32 InstanceIndex, int32 StepIndex);
	bool ApplyEventToQuest(int32 InstanceIndex, const FQuestEvent& Event);
	void EvaluateStep(int32 InstanceIndex);
	void TryCompleteStep(int32 InstanceIndex);
	void CompleteStep(int32 InstanceIndex);
	void TakeBranch(int32 InstanceIndex, int32 BranchIndex);
	void FinishQuestInternal(int32 InstanceIndex, EQuestStatus FinalStatus);
	bool IsStepComplete(const FQuestInstance& Instance) const;
	int32 GetSequentialActiveIndex(const FQuestInstance& Instance) const;
	bool IsObjectiveAcceptingInput(const FQuestInstance& Instance, int32 ObjectiveIndex, int32 SequentialIndex) const;
	void SetObjectiveState(FQuestInstance& Instance, int32 ObjectiveIndex, const FQuestObjectiveState& NewState);
	void EvaluateAll();

	void GrantTagInternal(const FGameplayTag& Tag);
	void GrantTagsInternal(const FGameplayTagContainer& Tags);
	void RemoveTagInternal(const FGameplayTag& Tag);
	void RemoveTagsInternal(const FGameplayTagContainer& Tags);
	void SetTrackedInternal(const FGameplayTag& QuestTag);

	void BuildView(const FQuestInstance& Instance, FQuestView& OutView) const;

	// Notifications
	void Notify(FQuestPendingNotification::EType Type, const FGameplayTag& Tag, const FGameplayTag& SubTag = FGameplayTag(), int32 ValueA = 0, int32 ValueB = 0, const FText& Text = FText());
	void OnOutermostScopeEnd();
	void BroadcastPendingNotifications();

	// Replication callbacks (clients)
	void HandleReplicatedAdd(FQuestInstance& Instance);
	void HandleReplicatedChange(FQuestInstance& Instance);
	void HandleReplicatedRemove(FQuestInstance& Instance);
	void CacheReplicatedState(FQuestInstance& Instance);
	void ResolveDefinition(FQuestInstance& Instance) const;
	void ScheduleNotificationFlush();

	/** Strong reference so the database loaded from settings is not garbage collected. Set in BeginPlay. */
	UPROPERTY(Transient)
	TObjectPtr<UQuestDatabase> CachedDatabase;

	TArray<FQuestPendingNotification> PendingNotifications;
	int32 ProcessingDepth = 0;
	bool bEvaluationPending = false;
	bool bFlushScheduled = false;

	/** Transitions taken during the current operation; guards against graph loops that never wait (A -> B -> A). */
	int32 TransitionCount = 0;
};

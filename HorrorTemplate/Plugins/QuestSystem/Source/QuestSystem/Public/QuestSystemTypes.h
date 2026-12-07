// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "QuestSystemTypes.generated.h"

class UQuestDefinition;

QUESTSYSTEM_API DECLARE_LOG_CATEGORY_EXTERN(LogQuestSystem, Log, All);

/** Lifecycle state of a quest for one quest manager. */
UENUM(BlueprintType)
enum class EQuestStatus : uint8
{
	/** Never started (or reset). */
	Inactive,
	Active,
	Completed,
	Failed,
	Abandoned
};

/** How the required objectives of a step complete the step. */
UENUM(BlueprintType)
enum class EQuestStepCompletionMode : uint8
{
	/** Every required objective must be completed. */
	AllRequired UMETA(DisplayName = "All Required Objectives"),
	/** Completing any single required objective completes the step ("do one of these"). */
	AnyRequired UMETA(DisplayName = "Any Required Objective")
};

/** What happens when a step is left through one of its outputs. Filled in by the quest graph editor. */
UENUM(BlueprintType)
enum class EQuestTransitionType : uint8
{
	GoToStep,
	CompleteQuest,
	FailQuest,
	/** Unconnected branch: stay in the step (the branch still grants/removes its tags and fires OnQuestBranchTaken). */
	None
};

/** Compiled link between steps (one per graph output pin). */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestTransition
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EQuestTransitionType Type = EQuestTransitionType::CompleteQuest;

	/** Stable id of the target step (used by save games). */
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FGuid TargetStepId;

	/** Index of the target step in UQuestDefinition::Steps (resolved by the graph compiler). */
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 TargetStepIndex = INDEX_NONE;
};

/** Which actor the quest manager component lives on. Used by UQuestFunctionLibrary::GetQuestManager. */
UENUM(BlueprintType)
enum class EQuestManagerLocation : uint8
{
	/** One shared quest log for the whole session (single player, co-op with shared progress). */
	GameState,
	/** One quest log per player, replicated to everyone. */
	PlayerState,
	/** One quest log per player, lives on the controller. */
	PlayerController
};

/**
 * Something that happened in the game and may progress objectives.
 * Report it with UQuestManagerComponent::ReportEvent or UQuestFunctionLibrary::ReportQuestEvent.
 *
 * EventTag is matched hierarchically: an event "Event.Kill.Wolf" progresses an objective listening to "Event.Kill".
 * ContextTags must contain all of the objective's RequiredContextTags (exact match).
 */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestEvent
{
	GENERATED_BODY()

	FQuestEvent() = default;

	explicit FQuestEvent(const FGameplayTag& InEventTag, int32 InAmount = 1, const FGameplayTagContainer& InContextTags = FGameplayTagContainer())
		: EventTag(InEventTag)
		, ContextTags(InContextTags)
		, Amount(InAmount)
	{
	}

	/** What happened (e.g. Event.Kill, Event.Reach.Warehouse, Quest.Tutorial.TakeTools). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTag EventTag;

	/** Extra description of the event (e.g. Enemy.Wolf, Item.Wood). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTagContainer ContextTags;

	/** Counter objectives add this value; "have amount" objectives treat it as the absolute current amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Amount = 1;

	/** Optional: who caused the event. Not used by the built-in objectives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TObjectPtr<UObject> Instigator = nullptr;
};

/** Runtime progress of one objective. The same shape is used by every objective type. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjectiveState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	int32 CurrentCount = 0;

	UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	bool bCompleted = false;

	bool operator==(const FQuestObjectiveState& Other) const
	{
		return CurrentCount == Other.CurrentCount && bCompleted == Other.bCompleted;
	}

	bool operator!=(const FQuestObjectiveState& Other) const { return !(*this == Other); }
};

/** UI-friendly snapshot of one objective. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjectiveView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FGameplayTag ObjectiveTag;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 CurrentCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 TargetCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bCompleted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bOptional = false;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bHidden = false;

	/** True when the objective currently accepts events (not completed and, in sequential steps, its turn has come). */
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bActive = false;
};

/** UI-friendly snapshot of one quest. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FGameplayTag QuestTag;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UQuestDefinition> Definition = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EQuestStatus Status = EQuestStatus::Inactive;

	/** Index into UQuestDefinition::Steps (internal, mostly for debugging). */
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 StepIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FGameplayTag StepTag;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText StepTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText StepDescription;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	TArray<FQuestObjectiveView> Objectives;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	bool bTracked = false;
};

/**
 * Saved progress of one objective or branch condition.
 * Objectives are matched back by ObjectiveTag (then Index), branches by Id (then Index).
 */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestObjectiveSaveData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTag ObjectiveTag;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGuid Id;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Index = INDEX_NONE;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FQuestObjectiveState State;
};

/** Saved state of one quest. */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestSaveEntry
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTag QuestTag;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EQuestStatus Status = EQuestStatus::Inactive;

	/** Stable id of the current step (survives reordering / editing the graph). */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGuid StepId;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FQuestObjectiveSaveData> Objectives;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FQuestObjectiveSaveData> Branches;
};

/**
 * Whole quest manager state. Put it in a USaveGame as a UPROPERTY, or stream it through any FArchive with operator<<
 * (UQuestManagerComponent::SerializeQuestState does that for you).
 */
USTRUCT(BlueprintType)
struct QUESTSYSTEM_API FQuestSaveData
{
	GENERATED_BODY()

	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Version = CurrentVersion;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FQuestSaveEntry> Quests;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTagContainer GrantedTags;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTag TrackedQuest;
};

/**
 * Binary serialization of the save data. Tags are written as strings, so the data survives tag table changes
 * (unknown tags are dropped on load) and works with plain FMemoryWriter / FMemoryReader archives.
 */
QUESTSYSTEM_API FArchive& operator<<(FArchive& Ar, FQuestSaveData& Data);

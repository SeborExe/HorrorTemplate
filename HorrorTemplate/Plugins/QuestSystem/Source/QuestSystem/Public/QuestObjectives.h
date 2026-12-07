// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "QuestSystemTypes.h"
#include "UObject/Object.h"
#include "QuestObjectives.generated.h"

class UQuestManagerComponent;

/**
 * Base objective: completed by a single matching event.
 *
 * Objectives are pure data + rules: they never store progress themselves. Progress lives in FQuestObjectiveState,
 * owned by the quest manager, so one UQuestDefinition can be shared by any number of players.
 *
 * To add a new objective type in C++: derive from this struct (USTRUCT), override the virtuals and it will
 * appear in the objective type picker of every quest step and branch.
 * To add one in Blueprint: subclass UQuestObjectiveLogic and use FQuestObjective_Custom.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Single Event"))
struct QUESTSYSTEM_API FQuestObjective
{
	GENERATED_BODY()

	FQuestObjective() = default;
	FQuestObjective(const FQuestObjective&) = default;
	FQuestObjective(FQuestObjective&&) = default;
	FQuestObjective& operator=(const FQuestObjective&) = default;
	FQuestObjective& operator=(FQuestObjective&&) = default;
	virtual ~FQuestObjective() = default;

	/** Identifies the objective inside its step (UI, markers, save data). Also the event tag listened to when EventTag is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FGameplayTag ObjectiveTag;

	/** Event that progresses this objective. Leave empty to listen to ObjectiveTag. Matched hierarchically. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FGameplayTag EventTag;

	/** The event's ContextTags must contain all of these (exact). E.g. EventTag = Event.Kill, RequiredContextTags = Enemy.Wolf. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FGameplayTagContainer RequiredContextTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (MultiLine = true))
	FText Description;

	/** Optional objectives never block step completion (unless the step has no required objectives at all). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bOptional = false;

	/** Hint for UI: the objective still works but should not be listed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bHidden = false;

	/** Tag the objective listens to. */
	FGameplayTag GetListenedEventTag() const { return EventTag.IsValid() ? EventTag : ObjectiveTag; }

	/** Count shown as "x / Target" and used to decide completion. */
	virtual int32 GetTargetCount() const { return 1; }

	/** Does this event concern this objective at all. */
	virtual bool MatchesEvent(const FQuestEvent& Event) const;

	/** Apply a matching event. Return true if State changed. */
	virtual bool HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const;

	/**
	 * Passive check, called when the step starts and whenever granted tags change.
	 * Return true if State changed. Default: does nothing.
	 */
	virtual bool EvaluateState(const UQuestManagerComponent& Manager, FQuestObjectiveState& State) const { return false; }

	/** Completed objectives normally ignore further events. Return true to keep receiving them (progress can go back). */
	virtual bool CanRegress() const { return false; }

#if WITH_EDITOR
	/** Append designer errors (shown by Data Validation). */
	virtual void ValidateObjective(TArray<FText>& OutErrors) const;
#endif
};

/** Completed after N matching events (each adds Event.Amount). "Kill 5 wolves", "Repair 3 hulls". */
USTRUCT(BlueprintType, meta = (DisplayName = "Counter"))
struct QUESTSYSTEM_API FQuestObjective_Counter : public FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = 1))
	int32 RequiredCount = 1;

	virtual int32 GetTargetCount() const override { return FMath::Max(1, RequiredCount); }
	virtual bool HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const override;

#if WITH_EDITOR
	virtual void ValidateObjective(TArray<FText>& OutErrors) const override;
#endif
};

/**
 * Event.Amount is the absolute amount the player currently has. "Have 200 kg of scrap in the warehouse".
 * Report the new total every time it changes.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Have Amount"))
struct QUESTSYSTEM_API FQuestObjective_HaveAmount : public FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (ClampMin = 1))
	int32 RequiredAmount = 1;

	/** If true, the objective becomes incomplete again when the amount drops before the step is finished. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bCanRegress = false;

	virtual int32 GetTargetCount() const override { return FMath::Max(1, RequiredAmount); }
	virtual bool HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const override;
	virtual bool CanRegress() const override { return bCanRegress; }

#if WITH_EDITOR
	virtual void ValidateObjective(TArray<FText>& OutErrors) const override;
#endif
};

/**
 * Completed by granted tags on the quest manager, not by events. "Finish quest X" (quests grant their tag on
 * completion), "Unlock the saw", world-state checks.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Has Granted Tags"))
struct QUESTSYSTEM_API FQuestObjective_HasTags : public FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FGameplayTagContainer RequiredTags;

	/** True: every tag is needed (progress shows x / N). False: any one tag is enough. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bRequireAll = true;

	/** If true, removing a tag makes the objective incomplete again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bCanRegress = false;

	virtual int32 GetTargetCount() const override;
	virtual bool MatchesEvent(const FQuestEvent& Event) const override { return false; }
	virtual bool EvaluateState(const UQuestManagerComponent& Manager, FQuestObjectiveState& State) const override;
	virtual bool CanRegress() const override { return bCanRegress; }

#if WITH_EDITOR
	virtual void ValidateObjective(TArray<FText>& OutErrors) const override;
#endif
};

/**
 * Blueprint-extensible objective rules. Subclass in Blueprint, override the functions and pick the class in an
 * FQuestObjective_Custom. The logic runs on the class default object, so it must be stateless: everything it needs
 * comes in through the parameters and all progress goes into State.
 */
UCLASS(Abstract, Blueprintable, BlueprintType)
class QUESTSYSTEM_API UQuestObjectiveLogic : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quest")
	int32 GetTargetCount() const;

	/** Called for events that already matched EventTag / RequiredContextTags. Return true if State changed. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quest")
	bool HandleEvent(const FQuestEvent& Event, UPARAM(ref) FQuestObjectiveState& State) const;

	/** Passive check (step start, granted tags changed). Return true if State changed. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quest")
	bool EvaluateState(UQuestManagerComponent* Manager, UPARAM(ref) FQuestObjectiveState& State) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Quest")
	bool CanRegress() const;
};

/** Objective whose rules come from a Blueprint subclass of UQuestObjectiveLogic. */
USTRUCT(BlueprintType, meta = (DisplayName = "Custom (Blueprint Logic)"))
struct QUESTSYSTEM_API FQuestObjective_Custom : public FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TSubclassOf<UQuestObjectiveLogic> LogicClass;

	virtual int32 GetTargetCount() const override;
	virtual bool HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const override;
	virtual bool EvaluateState(const UQuestManagerComponent& Manager, FQuestObjectiveState& State) const override;
	virtual bool CanRegress() const override;

#if WITH_EDITOR
	virtual void ValidateObjective(TArray<FText>& OutErrors) const override;
#endif

private:
	const UQuestObjectiveLogic* GetLogic() const;
};

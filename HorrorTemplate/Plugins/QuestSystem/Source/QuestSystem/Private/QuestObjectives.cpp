// Quest System plugin

#include "QuestObjectives.h"

#include "QuestManagerComponent.h"

#define LOCTEXT_NAMESPACE "QuestObjectives"

// ---------------------------------------------------------------------------------------------------------------------
// FQuestObjective
// ---------------------------------------------------------------------------------------------------------------------

bool FQuestObjective::MatchesEvent(const FQuestEvent& Event) const
{
	const FGameplayTag Listened = GetListenedEventTag();
	if (!Listened.IsValid() || !Event.EventTag.IsValid())
	{
		return false;
	}

	return Event.EventTag.MatchesTag(Listened) && Event.ContextTags.HasAllExact(RequiredContextTags);
}

bool FQuestObjective::HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const
{
	if (State.bCompleted)
	{
		return false;
	}

	State.CurrentCount = 1;
	State.bCompleted = true;
	return true;
}

#if WITH_EDITOR
void FQuestObjective::ValidateObjective(TArray<FText>& OutErrors) const
{
	if (!GetListenedEventTag().IsValid())
	{
		OutErrors.Add(LOCTEXT("MissingEventTag", "Needs an ObjectiveTag or an EventTag, otherwise no event can complete it."));
	}
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FQuestObjective_Counter
// ---------------------------------------------------------------------------------------------------------------------

bool FQuestObjective_Counter::HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const
{
	const int32 Target = GetTargetCount();
	const FQuestObjectiveState Before = State;

	State.CurrentCount = FMath::Clamp(State.CurrentCount + Event.Amount, 0, Target);
	State.bCompleted = State.bCompleted || State.CurrentCount >= Target;

	return State != Before;
}

#if WITH_EDITOR
void FQuestObjective_Counter::ValidateObjective(TArray<FText>& OutErrors) const
{
	FQuestObjective::ValidateObjective(OutErrors);
	if (RequiredCount < 1)
	{
		OutErrors.Add(FText::Format(LOCTEXT("CounterTarget", "Counter objective {0}: RequiredCount must be at least 1."), FText::FromString(ObjectiveTag.ToString())));
	}
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FQuestObjective_HaveAmount
// ---------------------------------------------------------------------------------------------------------------------

bool FQuestObjective_HaveAmount::HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const
{
	const int32 Target = GetTargetCount();
	const FQuestObjectiveState Before = State;

	State.CurrentCount = FMath::Max(0, Event.Amount);
	const bool bReached = State.CurrentCount >= Target;
	State.bCompleted = bCanRegress ? bReached : (State.bCompleted || bReached);

	return State != Before;
}

#if WITH_EDITOR
void FQuestObjective_HaveAmount::ValidateObjective(TArray<FText>& OutErrors) const
{
	FQuestObjective::ValidateObjective(OutErrors);
	if (RequiredAmount < 1)
	{
		OutErrors.Add(FText::Format(LOCTEXT("HaveAmountTarget", "Have Amount objective {0}: RequiredAmount must be at least 1."), FText::FromString(ObjectiveTag.ToString())));
	}
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// FQuestObjective_HasTags
// ---------------------------------------------------------------------------------------------------------------------

int32 FQuestObjective_HasTags::GetTargetCount() const
{
	return bRequireAll ? FMath::Max(1, RequiredTags.Num()) : 1;
}

bool FQuestObjective_HasTags::EvaluateState(const UQuestManagerComponent& Manager, FQuestObjectiveState& State) const
{
	if (State.bCompleted && !bCanRegress)
	{
		return false;
	}

	const FQuestObjectiveState Before = State;
	const FGameplayTagContainer& Granted = Manager.GetGrantedTags();

	int32 Matched = 0;
	for (const FGameplayTag& Tag : RequiredTags)
	{
		if (Granted.HasTagExact(Tag))
		{
			++Matched;
		}
	}

	const bool bReached = RequiredTags.IsEmpty() ? false : (bRequireAll ? Matched == RequiredTags.Num() : Matched > 0);
	State.CurrentCount = FMath::Min(Matched, GetTargetCount());
	State.bCompleted = bCanRegress ? bReached : (State.bCompleted || bReached);

	return State != Before;
}

#if WITH_EDITOR
void FQuestObjective_HasTags::ValidateObjective(TArray<FText>& OutErrors) const
{
	if (RequiredTags.IsEmpty())
	{
		OutErrors.Add(FText::Format(LOCTEXT("HasTagsEmpty", "Has Granted Tags objective {0}: RequiredTags is empty, it can never complete."), FText::FromString(ObjectiveTag.ToString())));
	}
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// UQuestObjectiveLogic
// ---------------------------------------------------------------------------------------------------------------------

int32 UQuestObjectiveLogic::GetTargetCount_Implementation() const
{
	return 1;
}

bool UQuestObjectiveLogic::HandleEvent_Implementation(const FQuestEvent& Event, FQuestObjectiveState& State) const
{
	if (State.bCompleted)
	{
		return false;
	}

	State.CurrentCount = 1;
	State.bCompleted = true;
	return true;
}

bool UQuestObjectiveLogic::EvaluateState_Implementation(UQuestManagerComponent* Manager, FQuestObjectiveState& State) const
{
	return false;
}

bool UQuestObjectiveLogic::CanRegress_Implementation() const
{
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// FQuestObjective_Custom
// ---------------------------------------------------------------------------------------------------------------------

const UQuestObjectiveLogic* FQuestObjective_Custom::GetLogic() const
{
	return LogicClass ? GetDefault<UQuestObjectiveLogic>(LogicClass.Get()) : nullptr;
}

int32 FQuestObjective_Custom::GetTargetCount() const
{
	const UQuestObjectiveLogic* Logic = GetLogic();
	return Logic ? FMath::Max(1, Logic->GetTargetCount()) : 1;
}

bool FQuestObjective_Custom::HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const
{
	const UQuestObjectiveLogic* Logic = GetLogic();
	return Logic ? Logic->HandleEvent(Event, State) : false;
}

bool FQuestObjective_Custom::EvaluateState(const UQuestManagerComponent& Manager, FQuestObjectiveState& State) const
{
	const UQuestObjectiveLogic* Logic = GetLogic();
	// Blueprint functions cannot take const object pointers; the logic is documented as read-only.
	return Logic ? Logic->EvaluateState(const_cast<UQuestManagerComponent*>(&Manager), State) : false;
}

bool FQuestObjective_Custom::CanRegress() const
{
	const UQuestObjectiveLogic* Logic = GetLogic();
	return Logic ? Logic->CanRegress() : false;
}

#if WITH_EDITOR
void FQuestObjective_Custom::ValidateObjective(TArray<FText>& OutErrors) const
{
	if (!LogicClass)
	{
		OutErrors.Add(FText::Format(LOCTEXT("CustomNoLogic", "Custom objective {0}: LogicClass is not set."), FText::FromString(ObjectiveTag.ToString())));
	}
}
#endif

#undef LOCTEXT_NAMESPACE

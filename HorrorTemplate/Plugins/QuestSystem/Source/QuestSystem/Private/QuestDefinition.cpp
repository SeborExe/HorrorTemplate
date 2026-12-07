// Quest System plugin

#include "QuestDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "QuestDefinition"

int32 FQuestStep::FindObjectiveIndex(const FGameplayTag& ObjectiveTag) const
{
	if (!ObjectiveTag.IsValid())
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index < Objectives.Num(); ++Index)
	{
		const FQuestObjective* Objective = Objectives[Index].GetPtr<FQuestObjective>();
		if (Objective && Objective->ObjectiveTag == ObjectiveTag)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 FQuestStep::FindBranchIndex(const FGuid& BranchId) const
{
	if (!BranchId.IsValid())
	{
		return INDEX_NONE;
	}

	return Branches.IndexOfByPredicate([&BranchId](const FQuestBranch& Branch)
	{
		return Branch.BranchId == BranchId;
	});
}

int32 UQuestDefinition::FindStepIndex(const FGuid& StepId) const
{
	if (!StepId.IsValid())
	{
		return INDEX_NONE;
	}

	return Steps.IndexOfByPredicate([&StepId](const FQuestStep& Step)
	{
		return Step.StepId == StepId;
	});
}

int32 UQuestDefinition::FindStepIndexByTag(const FGameplayTag& StepTag) const
{
	if (!StepTag.IsValid())
	{
		return INDEX_NONE;
	}

	return Steps.IndexOfByPredicate([&StepTag](const FQuestStep& Step)
	{
		return Step.StepTag == StepTag;
	});
}

int32 UQuestDefinition::ResolveTransitionTarget(const FQuestTransition& Transition) const
{
	if (Transition.Type != EQuestTransitionType::GoToStep)
	{
		return INDEX_NONE;
	}

	if (Steps.IsValidIndex(Transition.TargetStepIndex) && Steps[Transition.TargetStepIndex].StepId == Transition.TargetStepId)
	{
		return Transition.TargetStepIndex;
	}
	return FindStepIndex(Transition.TargetStepId);
}

#if WITH_EDITOR
EDataValidationResult UQuestDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	auto AddError = [&Context, &Result](const FText& Text)
	{
		Context.AddError(Text);
		Result = EDataValidationResult::Invalid;
	};

	auto StepName = [](const FQuestStep& Step, int32 Index)
	{
		return Step.Title.IsEmpty() ? FText::Format(LOCTEXT("StepIndexName", "Step {0}"), Index) : Step.Title;
	};

	if (!QuestTag.IsValid())
	{
		AddError(LOCTEXT("NoQuestTag", "QuestTag is not set."));
	}

	if (Steps.IsEmpty())
	{
		AddError(LOCTEXT("NoSteps", "Quest has no steps. Open the quest graph and connect Start to a Step node."));
	}
	else if (StartTransition.Type == EQuestTransitionType::GoToStep && ResolveTransitionTarget(StartTransition) == INDEX_NONE)
	{
		AddError(LOCTEXT("BadStart", "The Start node does not lead to a valid step. Re-save the quest from the quest graph editor."));
	}

	for (int32 StepIndex = 0; StepIndex < Steps.Num(); ++StepIndex)
	{
		const FQuestStep& Step = Steps[StepIndex];
		const FText Name = StepName(Step, StepIndex);
		TSet<FGameplayTag> SeenObjectiveTags;

		for (int32 ObjectiveIndex = 0; ObjectiveIndex < Step.Objectives.Num(); ++ObjectiveIndex)
		{
			const FQuestObjective* Objective = Step.GetObjective(ObjectiveIndex);
			if (!Objective)
			{
				AddError(FText::Format(LOCTEXT("EmptyObjective", "{0}, objective {1}: no objective type selected."), Name, ObjectiveIndex));
				continue;
			}

			TArray<FText> Errors;
			Objective->ValidateObjective(Errors);
			for (const FText& Error : Errors)
			{
				AddError(FText::Format(LOCTEXT("ObjectiveError", "{0}, objective {1}: {2}"), Name, ObjectiveIndex, Error));
			}

			if (!Objective->ObjectiveTag.IsValid())
			{
				Context.AddWarning(FText::Format(LOCTEXT("NoObjectiveTag", "{0}, objective {1}: no ObjectiveTag (markers, CompleteObjective and save matching need it)."), Name, ObjectiveIndex));
			}
			else
			{
				bool bAlreadySeen = false;
				SeenObjectiveTags.Add(Objective->ObjectiveTag, &bAlreadySeen);
				if (bAlreadySeen)
				{
					AddError(FText::Format(LOCTEXT("DuplicateObjective", "{0}: ObjectiveTag {1} is used more than once."), Name, FText::FromString(Objective->ObjectiveTag.ToString())));
				}
			}
		}

		for (int32 BranchIndex = 0; BranchIndex < Step.Branches.Num(); ++BranchIndex)
		{
			const FQuestBranch& Branch = Step.Branches[BranchIndex];
			const FQuestObjective* Condition = Branch.GetCondition();
			if (!Condition)
			{
				AddError(FText::Format(LOCTEXT("NoCondition", "{0}, branch '{1}': no condition selected, it can never be taken."), Name, Branch.Label));
				continue;
			}

			TArray<FText> Errors;
			Condition->ValidateObjective(Errors);
			for (const FText& Error : Errors)
			{
				AddError(FText::Format(LOCTEXT("BranchError", "{0}, branch '{1}': {2}"), Name, Branch.Label, Error));
			}

			if (!Branch.BranchId.IsValid())
			{
				AddError(FText::Format(LOCTEXT("BranchNoId", "{0}, branch '{1}': missing id. Re-save the quest from the quest graph editor."), Name, Branch.Label));
			}
		}
	}

	if (bAutoStart && RequiredTags.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("AutoStartNoReq", "Auto Start with no RequiredTags: the quest starts as soon as the game starts."));
	}

	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE

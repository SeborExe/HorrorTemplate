// Quest System plugin - editor

#include "QuestGraphCompiler.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "QuestDefinition.h"
#include "QuestGraphNodes.h"
#include "QuestGraphSchema.h"

#define LOCTEXT_NAMESPACE "QuestGraphCompiler"

UEdGraph* FQuestGraphCompiler::GetOrCreateGraph(UQuestDefinition* Quest)
{
	if (!Quest)
	{
		return nullptr;
	}

	if (!Quest->EdGraph)
	{
		Quest->Modify();

		UEdGraph* Graph = FBlueprintEditorUtils::CreateNewGraph(Quest, TEXT("QuestGraph"), UEdGraph::StaticClass(), UQuestGraphSchema::StaticClass());
		Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
		Quest->EdGraph = Graph;
	}

	return Quest->EdGraph;
}

FQuestGraphCompileResult FQuestGraphCompiler::Compile(UQuestDefinition* Quest)
{
	FQuestGraphCompileResult Result;
	if (!Quest || !Quest->EdGraph)
	{
		Result.Errors.Add(LOCTEXT("NoGraph", "The quest has no graph."));
		return Result;
	}

	// --- Collect nodes ------------------------------------------------------------------------------------------------

	UQuestGraphNode_Start* StartNode = nullptr;
	TArray<UQuestGraphNode_Step*> StepNodes;

	for (UEdGraphNode* Node : Quest->EdGraph->Nodes)
	{
		if (UQuestGraphNode_Start* AsStart = Cast<UQuestGraphNode_Start>(Node))
		{
			if (StartNode)
			{
				Result.Warnings.Add(LOCTEXT("ManyStarts", "More than one Start node; only the first one is used."));
			}
			else
			{
				StartNode = AsStart;
			}
		}
		else if (UQuestGraphNode_Step* AsStep = Cast<UQuestGraphNode_Step>(Node))
		{
			StepNodes.Add(AsStep);
		}
	}

	// Predictable order (left to right, top to bottom) so step indices in logs match the layout.
	StepNodes.Sort([](const UQuestGraphNode_Step& A, const UQuestGraphNode_Step& B)
	{
		return A.NodePosX != B.NodePosX ? A.NodePosX < B.NodePosX : A.NodePosY < B.NodePosY;
	});

	// --- Steps --------------------------------------------------------------------------------------------------------

	TMap<const UEdGraphNode*, int32> IndexByNode;
	TArray<FQuestStep> NewSteps;
	NewSteps.Reserve(StepNodes.Num());

	for (int32 Index = 0; Index < StepNodes.Num(); ++Index)
	{
		FQuestStep& Step = NewSteps.Add_GetRef(StepNodes[Index]->Step);
		Step.StepId = StepNodes[Index]->NodeGuid;
		IndexByNode.Add(StepNodes[Index], Index);
	}

	auto Resolve = [&IndexByNode](const UEdGraphPin* Pin, EQuestTransitionType WhenUnconnected)
	{
		FQuestTransition Transition;
		Transition.Type = WhenUnconnected;

		const UQuestGraphNode* Target = UQuestGraphNode::GetLinkedNode(Pin);
		if (const UQuestGraphNode_Step* TargetStep = Cast<UQuestGraphNode_Step>(Target))
		{
			Transition.Type = EQuestTransitionType::GoToStep;
			const int32* FoundIndex = IndexByNode.Find(TargetStep);
			Transition.TargetStepIndex = FoundIndex ? *FoundIndex : INDEX_NONE;
			Transition.TargetStepId = TargetStep->NodeGuid;
		}
		else if (const UQuestGraphNode_End* TargetEnd = Cast<UQuestGraphNode_End>(Target))
		{
			Transition.Type = TargetEnd->Result == EQuestGraphEndResult::Completed ? EQuestTransitionType::CompleteQuest : EQuestTransitionType::FailQuest;
		}
		return Transition;
	};

	for (int32 Index = 0; Index < StepNodes.Num(); ++Index)
	{
		const UQuestGraphNode_Step* Node = StepNodes[Index];
		FQuestStep& Step = NewSteps[Index];
		const FText StepName = Node->GetNodeTitle(ENodeTitleType::ListView);

		const UEdGraphPin* SuccessPin = Node->GetSuccessPin();
		if (!SuccessPin || SuccessPin->LinkedTo.IsEmpty())
		{
			if (!Step.Objectives.IsEmpty() || Step.Branches.IsEmpty())
			{
				Result.Warnings.Add(FText::Format(LOCTEXT("SuccessUnconnected", "'{0}': Success is not connected, finishing this step completes the quest."), StepName));
			}
		}
		Step.SuccessTransition = Resolve(SuccessPin, EQuestTransitionType::CompleteQuest);

		for (FQuestBranch& Branch : Step.Branches)
		{
			const UEdGraphPin* BranchPin = Node->GetBranchPin(Branch.BranchId);
			if (!BranchPin || BranchPin->LinkedTo.IsEmpty())
			{
				Result.Warnings.Add(FText::Format(LOCTEXT("BranchUnconnected", "'{0}': branch '{1}' is not connected, taking it keeps the quest in this step."), StepName, Branch.Label));
			}
			if (!Branch.GetCondition())
			{
				Result.Warnings.Add(FText::Format(LOCTEXT("BranchNoCondition", "'{0}': branch '{1}' has no condition and can never be taken."), StepName, Branch.Label));
			}
			Branch.Transition = Resolve(BranchPin, EQuestTransitionType::None);
		}

		for (int32 ObjectiveIndex = 0; ObjectiveIndex < Step.Objectives.Num(); ++ObjectiveIndex)
		{
			if (!Step.GetObjective(ObjectiveIndex))
			{
				Result.Errors.Add(FText::Format(LOCTEXT("EmptyObjective", "'{0}': objective {1} has no type selected."), StepName, ObjectiveIndex));
			}
		}
	}

	// --- Start ----------------------------------------------------------------------------------------------------------

	FQuestTransition NewStart;
	if (!StartNode)
	{
		Result.Errors.Add(LOCTEXT("NoStart", "The graph has no Start node."));
	}
	else
	{
		NewStart = Resolve(StartNode->GetOutputPin(), EQuestTransitionType::CompleteQuest);
		if (NewStart.Type != EQuestTransitionType::GoToStep)
		{
			Result.Errors.Add(LOCTEXT("StartUnconnected", "Connect the Start node to a step."));
		}
	}

	// --- Reachability -----------------------------------------------------------------------------------------------------

	TSet<int32> Reached;
	TArray<int32> Pending;
	if (NewStart.Type == EQuestTransitionType::GoToStep && NewSteps.IsValidIndex(NewStart.TargetStepIndex))
	{
		Pending.Add(NewStart.TargetStepIndex);
	}

	while (!Pending.IsEmpty())
	{
		const int32 Current = Pending.Pop();
		bool bAlreadyReached = false;
		Reached.Add(Current, &bAlreadyReached);
		if (bAlreadyReached)
		{
			continue;
		}

		const FQuestStep& Step = NewSteps[Current];
		if (Step.SuccessTransition.Type == EQuestTransitionType::GoToStep && NewSteps.IsValidIndex(Step.SuccessTransition.TargetStepIndex))
		{
			Pending.Add(Step.SuccessTransition.TargetStepIndex);
		}
		for (const FQuestBranch& Branch : Step.Branches)
		{
			if (Branch.Transition.Type == EQuestTransitionType::GoToStep && NewSteps.IsValidIndex(Branch.Transition.TargetStepIndex))
			{
				Pending.Add(Branch.Transition.TargetStepIndex);
			}
		}
	}

	for (int32 Index = 0; Index < StepNodes.Num(); ++Index)
	{
		if (!Reached.Contains(Index))
		{
			Result.Warnings.Add(FText::Format(LOCTEXT("Unreachable", "'{0}' cannot be reached from Start (only SetQuestStep can enter it)."), StepNodes[Index]->GetNodeTitle(ENodeTitleType::ListView)));
		}
	}

	// --- Write back only if something changed (opening the editor must not dirty the asset) --------------------------------

	bool bChanged = NewSteps.Num() != Quest->Steps.Num()
		|| !FQuestTransition::StaticStruct()->CompareScriptStruct(&NewStart, &Quest->StartTransition, PPF_None);

	for (int32 Index = 0; !bChanged && Index < NewSteps.Num(); ++Index)
	{
		bChanged = !FQuestStep::StaticStruct()->CompareScriptStruct(&NewSteps[Index], &Quest->Steps[Index], PPF_None);
	}

	if (bChanged)
	{
		Quest->Modify();
		Quest->Steps = MoveTemp(NewSteps);
		Quest->StartTransition = NewStart;
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

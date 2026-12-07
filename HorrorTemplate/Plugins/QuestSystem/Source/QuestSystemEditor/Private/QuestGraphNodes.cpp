// Quest System plugin - editor

#include "QuestGraphNodes.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "QuestGraphSchema.h"

#define LOCTEXT_NAMESPACE "QuestGraphNodes"

namespace QuestGraphPins
{
	/** Single pin category: quest flow. */
	static const FName Category(TEXT("QuestFlow"));
	static const FName In(TEXT("In"));
	static const FName Start(TEXT("Start"));
	static const FName Success(TEXT("Success"));
}

namespace QuestGraphNodesPrivate
{
	const FLinearColor StartColor(0.10f, 0.55f, 0.20f);
	const FLinearColor StepColor(0.10f, 0.30f, 0.65f);
	const FLinearColor CompletedColor(0.15f, 0.60f, 0.15f);
	const FLinearColor FailedColor(0.70f, 0.12f, 0.12f);

	/** One line per objective for the node body, e.g. "- Kill wolves x5". */
	FString DescribeObjective(const FQuestObjective& Objective)
	{
		FString Line = Objective.Description.IsEmpty()
			? (Objective.ObjectiveTag.IsValid() ? Objective.ObjectiveTag.ToString() : Objective.GetListenedEventTag().ToString())
			: Objective.Description.ToString();

		if (Line.IsEmpty())
		{
			Line = TEXT("(objective)");
		}

		const int32 Target = Objective.GetTargetCount();
		if (Target > 1)
		{
			Line += FString::Printf(TEXT(" x%d"), Target);
		}
		if (Objective.bOptional)
		{
			Line += TEXT(" (optional)");
		}
		return FString(TEXT("- ")) + Line;
	}
}

// =====================================================================================================================
// UQuestGraphNode
// =====================================================================================================================

UEdGraphPin* UQuestGraphNode::GetInputPin() const
{
	return FindPin(QuestGraphPins::In, EGPD_Input);
}

UQuestGraphNode* UQuestGraphNode::GetLinkedNode(const UEdGraphPin* OutputPin)
{
	if (!OutputPin || OutputPin->LinkedTo.IsEmpty() || !OutputPin->LinkedTo[0])
	{
		return nullptr;
	}
	return Cast<UQuestGraphNode>(OutputPin->LinkedTo[0]->GetOwningNode());
}

bool UQuestGraphNode::CanCreateUnderSpecifiedSchema(const UEdGraphSchema* Schema) const
{
	return Schema && Schema->IsA<UQuestGraphSchema>();
}

void UQuestGraphNode::PinConnectionListChanged(UEdGraphPin* Pin)
{
	Super::PinConnectionListChanged(Pin);

	if (UEdGraph* Graph = GetGraph())
	{
		Graph->NotifyGraphChanged();
	}
}

// =====================================================================================================================
// Start
// =====================================================================================================================

void UQuestGraphNode_Start::AllocateDefaultPins()
{
	CreatePin(EGPD_Output, QuestGraphPins::Category, QuestGraphPins::Start);
}

FText UQuestGraphNode_Start::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("StartTitle", "Start");
}

FLinearColor UQuestGraphNode_Start::GetNodeTitleColor() const
{
	return QuestGraphNodesPrivate::StartColor;
}

FText UQuestGraphNode_Start::GetTooltipText() const
{
	return LOCTEXT("StartTooltip", "The quest begins here. Connect it to the first step.");
}

UEdGraphPin* UQuestGraphNode_Start::GetOutputPin() const
{
	return FindPin(QuestGraphPins::Start, EGPD_Output);
}

// =====================================================================================================================
// Step
// =====================================================================================================================

void UQuestGraphNode_Step::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, QuestGraphPins::Category, QuestGraphPins::In);
	CreatePin(EGPD_Output, QuestGraphPins::Category, QuestGraphPins::Success);

	for (const FQuestBranch& Branch : Step.Branches)
	{
		if (!Branch.BranchId.IsValid())
		{
			continue;
		}

		UEdGraphPin* Pin = CreatePin(EGPD_Output, QuestGraphPins::Category, MakeBranchPinName(Branch.BranchId));
		Pin->PinFriendlyName = Branch.Label.IsEmpty() ? LOCTEXT("UnnamedBranch", "Branch") : Branch.Label;
	}
}

void UQuestGraphNode_Step::ReconstructNode()
{
	Modify();

	TArray<UEdGraphPin*> OldPins = Pins;
	Pins.Reset();
	AllocateDefaultPins();

	// Keep links of pins that still exist (matched by name: In, Success, branch ids).
	TSet<UEdGraphPin*> MovedPins;
	for (UEdGraphPin* NewPin : Pins)
	{
		for (UEdGraphPin* OldPin : OldPins)
		{
			if (OldPin && !MovedPins.Contains(OldPin) && OldPin->PinName == NewPin->PinName && OldPin->Direction == NewPin->Direction)
			{
				NewPin->MovePersistentDataFromOldPin(*OldPin);
				MovedPins.Add(OldPin);
				break;
			}
		}
	}

	for (UEdGraphPin* OldPin : OldPins)
	{
		if (!OldPin)
		{
			continue;
		}
		if (!MovedPins.Contains(OldPin))
		{
			OldPin->BreakAllPinLinks(false);
		}
		UEdGraphNode::DestroyPin(OldPin);
	}
}

FText UQuestGraphNode_Step::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	const FText Title = Step.Title.IsEmpty() ? LOCTEXT("StepDefaultTitle", "Step") : Step.Title;
	if (TitleType != ENodeTitleType::FullTitle)
	{
		return Title;
	}

	// Extra lines are drawn under the title by the default node widget.
	FString Full = Title.ToString();
	if (Step.StepTag.IsValid())
	{
		Full += FString::Printf(TEXT("\n[%s]"), *Step.StepTag.ToString());
	}
	for (int32 Index = 0; Index < Step.Objectives.Num(); ++Index)
	{
		if (const FQuestObjective* Objective = Step.GetObjective(Index))
		{
			Full += TEXT("\n") + QuestGraphNodesPrivate::DescribeObjective(*Objective);
		}
	}
	if (Step.Objectives.IsEmpty())
	{
		Full += Step.Branches.IsEmpty() ? TEXT("\n(no objectives: passes straight through)") : TEXT("\n(no objectives: waits for a branch)");
	}
	return FText::FromString(Full);
}

FLinearColor UQuestGraphNode_Step::GetNodeTitleColor() const
{
	return QuestGraphNodesPrivate::StepColor;
}

FText UQuestGraphNode_Step::GetTooltipText() const
{
	return Step.Description.IsEmpty()
		? LOCTEXT("StepTooltip", "Quest step. Success leaves when the objectives are done; every branch pin leaves when its condition is met.")
		: Step.Description;
}

void UQuestGraphNode_Step::PostPlacedNewNode()
{
	Super::PostPlacedNewNode();
	EnsureBranchIds();
}

void UQuestGraphNode_Step::PostPasteNode()
{
	Super::PostPasteNode();

	// A pasted copy is a different step: fresh branch ids so saves never confuse the two.
	for (FQuestBranch& Branch : Step.Branches)
	{
		Branch.BranchId = FGuid::NewGuid();
	}
	ReconstructNode();
}

void UQuestGraphNode_Step::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	EnsureBranchIds();
	ReconstructNode();

	if (UEdGraph* Graph = GetGraph())
	{
		Graph->NotifyGraphChanged();
	}
}

void UQuestGraphNode_Step::EnsureBranchIds()
{
	TSet<FGuid> Seen;
	for (FQuestBranch& Branch : Step.Branches)
	{
		bool bAlreadySeen = false;
		if (Branch.BranchId.IsValid())
		{
			Seen.Add(Branch.BranchId, &bAlreadySeen);
		}

		if (!Branch.BranchId.IsValid() || bAlreadySeen)
		{
			Branch.BranchId = FGuid::NewGuid();
			Seen.Add(Branch.BranchId);
		}
	}
}

UEdGraphPin* UQuestGraphNode_Step::GetSuccessPin() const
{
	return FindPin(QuestGraphPins::Success, EGPD_Output);
}

UEdGraphPin* UQuestGraphNode_Step::GetBranchPin(const FGuid& BranchId) const
{
	return BranchId.IsValid() ? FindPin(MakeBranchPinName(BranchId), EGPD_Output) : nullptr;
}

// =====================================================================================================================
// End
// =====================================================================================================================

void UQuestGraphNode_End::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, QuestGraphPins::Category, QuestGraphPins::In);
}

FText UQuestGraphNode_End::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return Result == EQuestGraphEndResult::Completed ? LOCTEXT("EndCompleted", "Quest Completed") : LOCTEXT("EndFailed", "Quest Failed");
}

FLinearColor UQuestGraphNode_End::GetNodeTitleColor() const
{
	return Result == EQuestGraphEndResult::Completed ? QuestGraphNodesPrivate::CompletedColor : QuestGraphNodesPrivate::FailedColor;
}

FText UQuestGraphNode_End::GetTooltipText() const
{
	return Result == EQuestGraphEndResult::Completed
		? LOCTEXT("EndCompletedTooltip", "Completes the quest (grants its completion tags).")
		: LOCTEXT("EndFailedTooltip", "Fails the quest (grants its fail tags).");
}

void UQuestGraphNode_End::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (UEdGraph* Graph = GetGraph())
	{
		Graph->NotifyGraphChanged();
	}
}

#undef LOCTEXT_NAMESPACE

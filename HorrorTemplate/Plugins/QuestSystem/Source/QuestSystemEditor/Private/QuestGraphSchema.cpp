// Quest System plugin - editor

#include "QuestGraphSchema.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "QuestGraphNodes.h"

#define LOCTEXT_NAMESPACE "QuestGraphSchema"

void UQuestGraphSchema::CreateDefaultNodesForGraph(UEdGraph& Graph) const
{
	FGraphNodeCreator<UQuestGraphNode_Start> Creator(Graph);
	UQuestGraphNode_Start* StartNode = Creator.CreateNode();
	StartNode->NodePosX = -300;
	StartNode->NodePosY = 0;
	Creator.Finalize();
}

void UQuestGraphSchema::GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const
{
	const FText Category = LOCTEXT("QuestCategory", "Quest");

	// Step
	{
		TSharedPtr<FEdGraphSchemaAction_NewNode> Action = MakeShared<FEdGraphSchemaAction_NewNode>(
			Category,
			LOCTEXT("AddStep", "Step"),
			LOCTEXT("AddStepTooltip", "A quest step with objectives (Success pin) and optional branches such as Fail."),
			0);
		Action->NodeTemplate = NewObject<UQuestGraphNode_Step>(ContextMenuBuilder.OwnerOfTemporaries);
		ContextMenuBuilder.AddAction(Action);
	}

	// Quest Completed
	{
		TSharedPtr<FEdGraphSchemaAction_NewNode> Action = MakeShared<FEdGraphSchemaAction_NewNode>(
			Category,
			LOCTEXT("AddCompleted", "Quest Completed"),
			LOCTEXT("AddCompletedTooltip", "Ends the quest successfully."),
			0);
		UQuestGraphNode_End* Template = NewObject<UQuestGraphNode_End>(ContextMenuBuilder.OwnerOfTemporaries);
		Template->Result = EQuestGraphEndResult::Completed;
		Action->NodeTemplate = Template;
		ContextMenuBuilder.AddAction(Action);
	}

	// Quest Failed
	{
		TSharedPtr<FEdGraphSchemaAction_NewNode> Action = MakeShared<FEdGraphSchemaAction_NewNode>(
			Category,
			LOCTEXT("AddFailed", "Quest Failed"),
			LOCTEXT("AddFailedTooltip", "Ends the quest as failed."),
			0);
		UQuestGraphNode_End* Template = NewObject<UQuestGraphNode_End>(ContextMenuBuilder.OwnerOfTemporaries);
		Template->Result = EQuestGraphEndResult::Failed;
		Action->NodeTemplate = Template;
		ContextMenuBuilder.AddAction(Action);
	}
}

const FPinConnectionResponse UQuestGraphSchema::CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const
{
	if (!A || !B)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("NullPin", "Invalid pin"));
	}

	if (A->GetOwningNode() == B->GetOwningNode())
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("SameNode", "A step cannot lead to itself directly"));
	}

	if (A->Direction == B->Direction)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("SameDirection", "Connect an output to an input"));
	}

	// An output leads to exactly one node; connecting again replaces the old link. Inputs accept any number of links.
	const UEdGraphPin* OutputPin = A->Direction == EGPD_Output ? A : B;
	if (!OutputPin->LinkedTo.IsEmpty())
	{
		return FPinConnectionResponse(A == OutputPin ? CONNECT_RESPONSE_BREAK_OTHERS_A : CONNECT_RESPONSE_BREAK_OTHERS_B, LOCTEXT("Replace", "Replace the existing link"));
	}

	return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, FText());
}

FLinearColor UQuestGraphSchema::GetPinTypeColor(const FEdGraphPinType& PinType) const
{
	return FLinearColor::White;
}

#undef LOCTEXT_NAMESPACE

#include "DialogueGraphSchema.h"

#include "DialogueGraph.h"
#include "DialogueGraphNodes.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "DialogueGraphSchema"

// ---------------------------------------------------------------------------
// Akcja "nowy wezel"

UEdGraphNode* FDialogueGraphSchemaAction_NewNode::PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode)
{
	return SpawnNode(ParentGraph, FromPin, FMath::RoundToInt(Location.X), FMath::RoundToInt(Location.Y), bSelectNewNode);
}

UEdGraphNode* FDialogueGraphSchemaAction_NewNode::PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode)
{
	return SpawnNode(ParentGraph, FromPin, FMath::RoundToInt(Location.X), FMath::RoundToInt(Location.Y), bSelectNewNode);
}

UEdGraphNode* FDialogueGraphSchemaAction_NewNode::SpawnNode(UEdGraph* ParentGraph, UEdGraphPin* FromPin, int32 PosX, int32 PosY, bool bSelectNewNode)
{
	if (!ParentGraph || !NodeClass)
	{
		return nullptr;
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNode", "Add Dialogue Node"));
	ParentGraph->Modify();
	if (FromPin)
	{
		FromPin->GetOwningNode()->Modify();
	}

	UDialogueGraphNode* Node = NewObject<UDialogueGraphNode>(ParentGraph, NodeClass, NAME_None, RF_Transactional);
	Node->CreateNewGuid();
	Node->NodePosX = PosX;
	Node->NodePosY = PosY;
	ParentGraph->AddNode(Node, /*bUserAction*/ true, bSelectNewNode);
	Node->PostPlacedNewNode();
	Node->AllocateDefaultPins();
	Node->AutowireNewNode(FromPin);

	ParentGraph->NotifyGraphChanged();
	return Node;
}

// ---------------------------------------------------------------------------
// Schema

void UDialogueGraphSchema::CreateDefaultNodesForGraph(UEdGraph& Graph) const
{
	UDialogueGraphNode_Start* Start = UDialogueGraph::SpawnNode<UDialogueGraphNode_Start>(Graph, -350, 0);
	UDialogueGraphNode_Line* Line = UDialogueGraph::SpawnNode<UDialogueGraphNode_Line>(Graph, 0, 0);
	TryCreateConnection(Start->GetOutputPin(), Line->GetInputPin());
}

void UDialogueGraphSchema::GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const
{
	bool bAllowStart = true;
	bool bAllowLine = true;
	bool bAllowOption = true;
	bool bAllowBranch = true;

	if (const UEdGraphPin* FromPin = ContextMenuBuilder.FromPin)
	{
		const UEdGraphNode* FromNode = FromPin->GetOwningNode();
		const UDialogueGraphNode_Line* FromLine = Cast<UDialogueGraphNode_Line>(FromNode);
		const bool bFromOption = FromNode->IsA<UDialogueGraphNode_Option>();

		if (FromPin->Direction == EGPD_Output)
		{
			// Nowy wezel bedzie dzieckiem
			bAllowStart = false;
			bAllowOption = FromLine && !FromLine->HasContinueChildren();
			bAllowBranch = (FromLine && !FromLine->HasOptionChildren()) || bFromOption;
			bAllowLine = !(FromLine && FromLine->HasOptionChildren());
		}
		else
		{
			// Nowy wezel bedzie rodzicem (prowadzi DO FromNode)
			const bool bIntoLine = FromNode->IsA<UDialogueGraphNode_Line>();
			const bool bIntoBranch = FromNode->IsA<UDialogueGraphNode_Branch>();
			bAllowStart = bIntoLine;
			bAllowLine = true; // Kwestia -> Kwestia / Opcja / Warunek
			bAllowOption = bIntoLine || bIntoBranch;
			bAllowBranch = bIntoLine;
		}
	}

	const FText Category = LOCTEXT("Category", "Dialogue");

	if (bAllowStart)
	{
		ContextMenuBuilder.AddAction(MakeShared<FDialogueGraphSchemaAction_NewNode>(
			Category, LOCTEXT("AddStart", "Start"),
			LOCTEXT("AddStartTip", "Kandydat na poczatek rozmowy. Ma wlasne Requirements / BlockingRequirements."),
			0, UDialogueGraphNode_Start::StaticClass()));
	}
	if (bAllowLine)
	{
		ContextMenuBuilder.AddAction(MakeShared<FDialogueGraphSchemaAction_NewNode>(
			Category, LOCTEXT("AddLine", "Kwestia (Line)"),
			LOCTEXT("AddLineTip", "Kwestia rozmowcy. Prowadzi do kolejnej kwestii, do opcji, albo konczy rozmowe."),
			0, UDialogueGraphNode_Line::StaticClass()));
	}
	if (bAllowOption)
	{
		ContextMenuBuilder.AddAction(MakeShared<FDialogueGraphSchemaAction_NewNode>(
			Category, LOCTEXT("AddOption", "Opcja (Option)"),
			LOCTEXT("AddOptionTip", "Opcja do wyboru przez gracza. Ma Requirements, BlockingRequirements i Actions."),
			0, UDialogueGraphNode_Option::StaticClass()));
	}
	if (bAllowBranch)
	{
		ContextMenuBuilder.AddAction(MakeShared<FDialogueGraphSchemaAction_NewNode>(
			Category, LOCTEXT("AddBranch", "Warunek (Branch)"),
			LOCTEXT("AddBranchTip", "Warunkowe przejscie po kwestii lub opcji. Moze ich byc kilka - w grze wybierany jest pierwszy dostepny od gory."),
			0, UDialogueGraphNode_Branch::StaticClass()));
	}
}

const FPinConnectionResponse UDialogueGraphSchema::CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const
{
	if (!A || !B)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, FText::GetEmpty());
	}
	if (A->GetOwningNode() == B->GetOwningNode())
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("SameNode", "Nie mozna polaczyc wezla z samym soba"));
	}
	if (A->Direction == B->Direction)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("SameDirection", "Polacz wyjscie (prawa strona) z wejsciem (lewa strona)"));
	}

	const UEdGraphPin* OutPin = A->Direction == EGPD_Output ? A : B;
	const UEdGraphPin* InPin = OutPin == A ? B : A;
	const ECanCreateConnectionResponse ReplaceOut = OutPin == A ? CONNECT_RESPONSE_BREAK_OTHERS_A : CONNECT_RESPONSE_BREAK_OTHERS_B;

	if (OutPin->LinkedTo.Contains(InPin))
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("AlreadyLinked", "Juz polaczone"));
	}

	const UEdGraphNode* FromNode = OutPin->GetOwningNode();
	const UEdGraphNode* ToNode = InPin->GetOwningNode();
	const bool bToLine = ToNode->IsA<UDialogueGraphNode_Line>();
	const bool bToOption = ToNode->IsA<UDialogueGraphNode_Option>();
	const bool bToBranch = ToNode->IsA<UDialogueGraphNode_Branch>();

	if (FromNode->IsA<UDialogueGraphNode_Start>())
	{
		return bToLine
			? FPinConnectionResponse(ReplaceOut, LOCTEXT("StartToLine", "Rozpocznij od tej kwestii"))
			: FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("StartOnlyLine", "Start musi prowadzic do kwestii"));
	}

	if (FromNode->IsA<UDialogueGraphNode_Option>())
	{
		// MAKE (bez zrywania innych) - opcja moze miec kilku kandydatow, jak kwestia przy Continue
		if (bToLine)
		{
			return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, LOCTEXT("OptionToLine", "Dodaj kandydata (w grze wygrywa pierwszy dostepny od gory)"));
		}
		if (bToBranch)
		{
			return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, LOCTEXT("OptionToBranch", "Dodaj warunkowe przejscie"));
		}
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("OptionOnlyLine", "Opcja musi prowadzic do kwestii albo warunku"));
	}

	if (FromNode->IsA<UDialogueGraphNode_Branch>())
	{
		return bToLine
			? FPinConnectionResponse(ReplaceOut, LOCTEXT("BranchToLine", "Gdy warunek przejdzie, przejdz do tej kwestii"))
			: FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("BranchOnlyLine", "Warunek musi prowadzic do kwestii"));
	}

	if (const UDialogueGraphNode_Line* FromLine = Cast<UDialogueGraphNode_Line>(FromNode))
	{
		if (bToLine || bToBranch)
		{
			if (FromLine->HasOptionChildren())
			{
				return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW,
					LOCTEXT("LineHasOptions", "Ta kwestia ma juz opcje. Kwestia prowadzi albo do opcji, albo do kwestii / warunkow."));
			}
			// MAKE (bez zrywania innych) - kwestia moze miec kilku kandydatow Continue
			return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, bToLine
				? LOCTEXT("LineToLine", "Dodaj kandydata (w grze wygrywa pierwszy dostepny od gory)")
				: LOCTEXT("LineToBranch", "Dodaj warunkowe przejscie"));
		}
		if (bToOption)
		{
			if (FromLine->HasContinueChildren())
			{
				return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW,
					LOCTEXT("LineHasLine", "Ta kwestia prowadzi juz do kwestii / warunkow. Kwestia prowadzi albo do opcji, albo do kwestii / warunkow."));
			}
			return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, LOCTEXT("LineToOption", "Dodaj opcje"));
		}
	}

	return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("NotAllowed", "Niedozwolone polaczenie"));
}

FLinearColor UDialogueGraphSchema::GetPinTypeColor(const FEdGraphPinType& PinType) const
{
	return FLinearColor(0.9f, 0.9f, 0.9f);
}

#undef LOCTEXT_NAMESPACE

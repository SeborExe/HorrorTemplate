#include "DialogueGraphNodes.h"

#include "Dialogue/DialogueAction.h"
#include "Dialogue/DialogueRequirements.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "SDialogueGraphNode.h"

#define LOCTEXT_NAMESPACE "DialogueGraphNodes"

const FName FDialogueGraphPins::Category(TEXT("DialogueFlow"));
const FName FDialogueGraphPins::In(TEXT("In"));
const FName FDialogueGraphPins::Out(TEXT("Out"));

namespace DialogueGraphNodesPrivate
{
	void AppendRequirementLines(TArray<FString>& Lines, const TCHAR* Prefix, const TArray<FInstancedStruct>& Requirements)
	{
		for (const FInstancedStruct& Requirement : Requirements)
		{
			Lines.Add(FString::Printf(TEXT("%s %s"), Prefix, *DialogueRequirements::Describe(Requirement).ToString()));
		}
	}

	FText JoinLines(const TArray<FString>& Lines)
	{
		return FText::FromString(FString::Join(Lines, TEXT("\n")));
	}
}

// ---------------------------------------------------------------------------
// UDialogueGraphNode

TSharedPtr<SGraphNode> UDialogueGraphNode::CreateVisualWidget()
{
	return SNew(SDialogueGraphNode, this);
}

void UDialogueGraphNode::CreateInputPin()
{
	CreatePin(EGPD_Input, FDialogueGraphPins::Category, FDialogueGraphPins::In);
}

void UDialogueGraphNode::CreateOutputPin()
{
	CreatePin(EGPD_Output, FDialogueGraphPins::Category, FDialogueGraphPins::Out);
}

UEdGraphPin* UDialogueGraphNode::GetInputPin() const
{
	return FindPin(FDialogueGraphPins::In, EGPD_Input);
}

UEdGraphPin* UDialogueGraphNode::GetOutputPin() const
{
	return FindPin(FDialogueGraphPins::Out, EGPD_Output);
}

TArray<UDialogueGraphNode*> UDialogueGraphNode::GetChildNodes() const
{
	TArray<UDialogueGraphNode*> Result;
	if (const UEdGraphPin* Pin = GetOutputPin())
	{
		for (const UEdGraphPin* Linked : Pin->LinkedTo)
		{
			if (UDialogueGraphNode* Node = Linked ? Cast<UDialogueGraphNode>(Linked->GetOwningNode()) : nullptr)
			{
				Result.AddUnique(Node);
			}
		}
	}
	SortByPosition(Result);
	return Result;
}

TArray<UDialogueGraphNode*> UDialogueGraphNode::GetParentNodes() const
{
	TArray<UDialogueGraphNode*> Result;
	if (const UEdGraphPin* Pin = GetInputPin())
	{
		for (const UEdGraphPin* Linked : Pin->LinkedTo)
		{
			if (UDialogueGraphNode* Node = Linked ? Cast<UDialogueGraphNode>(Linked->GetOwningNode()) : nullptr)
			{
				Result.AddUnique(Node);
			}
		}
	}
	SortByPosition(Result);
	return Result;
}

TArray<UDialogueGraphNode*> UDialogueGraphNode::GetCandidateChildren() const
{
	return GetChildNodes().FilterByPredicate([](const UDialogueGraphNode* Node)
	{
		return Node->IsA<UDialogueGraphNode_Line>() || Node->IsA<UDialogueGraphNode_Branch>();
	});
}

bool UDialogueGraphNode::HasUnconditionalCandidate() const
{
	return GetCandidateChildren().ContainsByPredicate([](const UDialogueGraphNode* Node)
	{
		if (const UDialogueGraphNode_Line* Line = Cast<UDialogueGraphNode_Line>(Node))
		{
			return Line->IsUnconditional();
		}
		const UDialogueGraphNode_Branch* Branch = Cast<UDialogueGraphNode_Branch>(Node);
		return Branch && Branch->IsPathUnconditional();
	});
}

void UDialogueGraphNode::SortByPosition(TArray<UDialogueGraphNode*>& InOutNodes)
{
	InOutNodes.StableSort([](const UDialogueGraphNode& A, const UDialogueGraphNode& B)
	{
		return A.NodePosY != B.NodePosY ? A.NodePosY < B.NodePosY : A.NodePosX < B.NodePosX;
	});
}

void UDialogueGraphNode::AutowireNewNode(UEdGraphPin* FromPin)
{
	Super::AutowireNewNode(FromPin);

	if (!FromPin)
	{
		return;
	}

	UEdGraphPin* MyPin = FromPin->Direction == EGPD_Output ? GetInputPin() : GetOutputPin();
	if (MyPin && GetSchema()->TryCreateConnection(FromPin, MyPin))
	{
		FromPin->GetOwningNode()->NodeConnectionListChanged();
	}
}

// ---------------------------------------------------------------------------
// Start

void UDialogueGraphNode_Start::AllocateDefaultPins()
{
	CreateOutputPin();
}

FText UDialogueGraphNode_Start::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return Label.IsEmpty()
		? LOCTEXT("StartTitle", "START")
		: FText::Format(LOCTEXT("StartTitleLabel", "START: {0}"), FText::FromString(Label));
}

FText UDialogueGraphNode_Start::GetHeaderText() const
{
	return LOCTEXT("StartHeader", "START");
}

FText UDialogueGraphNode_Start::GetBodyText() const
{
	return FText::FromString(Label);
}

FText UDialogueGraphNode_Start::GetDetailsText() const
{
	TArray<FString> Lines;
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Wymaga:"), Requirements);
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Blokuje:"), BlockingRequirements);
	if (Lines.IsEmpty())
	{
		Lines.Add(TEXT("Zawsze dostepny"));
	}
	return DialogueGraphNodesPrivate::JoinLines(Lines);
}

FLinearColor UDialogueGraphNode_Start::GetBodyColor() const
{
	return FLinearColor(0.05f, 0.25f, 0.08f);
}

int32 UDialogueGraphNode_Start::GetOrderNumber() const
{
	const UEdGraph* Graph = GetGraph();
	if (!Graph)
	{
		return INDEX_NONE;
	}

	TArray<UDialogueGraphNode*> Starts;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UDialogueGraphNode_Start* Start = Cast<UDialogueGraphNode_Start>(Node))
		{
			Starts.Add(Start);
		}
	}
	if (Starts.Num() < 2)
	{
		return INDEX_NONE;
	}

	SortByPosition(Starts);
	return Starts.IndexOfByKey(this) + 1;
}

UDialogueGraphNode_Line* UDialogueGraphNode_Start::GetTargetLine() const
{
	for (UDialogueGraphNode* Child : GetChildNodes())
	{
		if (UDialogueGraphNode_Line* Line = Cast<UDialogueGraphNode_Line>(Child))
		{
			return Line;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------
// Line

void UDialogueGraphNode_Line::AllocateDefaultPins()
{
	CreateInputPin();
	CreateOutputPin();
}

void UDialogueGraphNode_Line::PostPasteNode()
{
	Super::PostPasteNode();
	DialogueNodeId = NAME_None; // kopia dostanie nowe, unikalne ID przy kompilacji
}

FText UDialogueGraphNode_Line::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return Text.IsEmpty() ? LOCTEXT("LineTitle", "Line") : Text;
}

FText UDialogueGraphNode_Line::GetHeaderText() const
{
	return SpeakerName.IsEmpty() ? LOCTEXT("DefaultSpeaker", "Rozmowca") : SpeakerName;
}

FText UDialogueGraphNode_Line::GetBodyText() const
{
	return Text.IsEmpty() ? LOCTEXT("EmptyLine", "(pusty tekst)") : Text;
}

FText UDialogueGraphNode_Line::GetDetailsText() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("ID: %s"), DialogueNodeId.IsNone() ? TEXT("(auto)") : *DialogueNodeId.ToString()));
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Wymaga:"), Requirements);
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Blokuje:"), BlockingRequirements);

	if (GetChildNodes().IsEmpty())
	{
		Lines.Add(TEXT("Koniec rozmowy"));
	}
	else if (HasContinueChildren() && !HasUnconditionalCandidate())
	{
		Lines.Add(TEXT("Gdy zaden warunek nie przejdzie: koniec rozmowy"));
	}
	return DialogueGraphNodesPrivate::JoinLines(Lines);
}

FLinearColor UDialogueGraphNode_Line::GetBodyColor() const
{
	return FLinearColor(0.06f, 0.12f, 0.28f);
}

int32 UDialogueGraphNode_Line::GetOrderNumber() const
{
	// Numer tylko, gdy kwestia jest kandydatem jednego rodzica (Kwestii / Opcji), ktory ma kilku kandydatow.
	// Przy kilku rodzicach kolejnosc moze byc rozna, wiec jej nie pokazujemy. Starty i Warunki pomijamy.
	const TArray<UDialogueGraphNode*> Parents = GetParentNodes().FilterByPredicate([](const UDialogueGraphNode* Node)
	{
		return Node->IsA<UDialogueGraphNode_Line>() || Node->IsA<UDialogueGraphNode_Option>();
	});
	if (Parents.Num() != 1)
	{
		return INDEX_NONE;
	}

	const TArray<UDialogueGraphNode*> Siblings = Parents[0]->GetCandidateChildren();
	if (Siblings.Num() < 2)
	{
		return INDEX_NONE;
	}
	const int32 Index = Siblings.IndexOfByKey(this);
	return Index == INDEX_NONE ? INDEX_NONE : Index + 1;
}

bool UDialogueGraphNode_Line::HasOptionChildren() const
{
	return GetChildNodes().ContainsByPredicate([](const UDialogueGraphNode* Node) { return Node->IsA<UDialogueGraphNode_Option>(); });
}

bool UDialogueGraphNode_Line::HasContinueChildren() const
{
	return !GetCandidateChildren().IsEmpty();
}

// ---------------------------------------------------------------------------
// Option

void UDialogueGraphNode_Option::AllocateDefaultPins()
{
	CreateInputPin();
	CreateOutputPin();
}

FText UDialogueGraphNode_Option::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return Text.IsEmpty() ? LOCTEXT("OptionTitle", "Option") : Text;
}

FText UDialogueGraphNode_Option::GetBodyText() const
{
	return Text.IsEmpty() ? LOCTEXT("EmptyOption", "(pusty tekst opcji)") : Text;
}

FText UDialogueGraphNode_Option::GetDetailsText() const
{
	TArray<FString> Lines;
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Wymaga:"), Requirements);
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Blokuje:"), BlockingRequirements);
	if (bShowWhenLocked && !Requirements.IsEmpty())
	{
		Lines.Add(TEXT("Widoczna gdy zablokowana"));
	}
	for (const UDialogueAction* Action : Actions)
	{
		Lines.Add(FString::Printf(TEXT("Akcja: %s"),
			Action ? *Action->GetDescription().ToString() : TEXT("(nie wybrano klasy)")));
	}
	if (GetChildNodes().IsEmpty())
	{
		Lines.Add(TEXT("-> koniec rozmowy"));
	}
	else if (!HasUnconditionalCandidate())
	{
		Lines.Add(TEXT("Gdy zaden warunek nie przejdzie: koniec rozmowy"));
	}
	return DialogueGraphNodesPrivate::JoinLines(Lines);
}

FLinearColor UDialogueGraphNode_Option::GetBodyColor() const
{
	return FLinearColor(0.30f, 0.14f, 0.02f);
}

int32 UDialogueGraphNode_Option::GetOrderNumber() const
{
	const TArray<UDialogueGraphNode*> Parents = GetParentNodes();
	if (Parents.IsEmpty())
	{
		return INDEX_NONE;
	}

	const TArray<UDialogueGraphNode*> Siblings = Parents[0]->GetChildNodes();
	const int32 Index = Siblings.IndexOfByKey(this);
	return Index == INDEX_NONE ? INDEX_NONE : Index + 1;
}

// ---------------------------------------------------------------------------
// Branch

void UDialogueGraphNode_Branch::AllocateDefaultPins()
{
	CreateInputPin();
	CreateOutputPin();
}

FText UDialogueGraphNode_Branch::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return Label.IsEmpty()
		? LOCTEXT("BranchTitle", "Warunek")
		: FText::Format(LOCTEXT("BranchTitleLabel", "Warunek: {0}"), FText::FromString(Label));
}

FText UDialogueGraphNode_Branch::GetHeaderText() const
{
	return LOCTEXT("BranchHeader", "WARUNEK");
}

FText UDialogueGraphNode_Branch::GetBodyText() const
{
	return FText::FromString(Label);
}

FText UDialogueGraphNode_Branch::GetDetailsText() const
{
	TArray<FString> Lines;
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Wymaga:"), Requirements);
	DialogueGraphNodesPrivate::AppendRequirementLines(Lines, TEXT("Blokuje:"), BlockingRequirements);
	if (Lines.IsEmpty())
	{
		Lines.Add(TEXT("Zawsze dostepny"));
	}
	if (!GetTargetLine())
	{
		Lines.Add(TEXT("-> koniec rozmowy"));
	}
	return DialogueGraphNodesPrivate::JoinLines(Lines);
}

FLinearColor UDialogueGraphNode_Branch::GetBodyColor() const
{
	return FLinearColor(0.20f, 0.06f, 0.26f);
}

int32 UDialogueGraphNode_Branch::GetOrderNumber() const
{
	const TArray<UDialogueGraphNode*> Parents = GetParentNodes();
	if (Parents.IsEmpty())
	{
		return INDEX_NONE;
	}

	// Rodzenstwo = wszyscy kandydaci rodzica (warunki i kwestie podpiete bezposrednio)
	const TArray<UDialogueGraphNode*> Siblings = Parents[0]->GetChildNodes();
	const int32 Index = Siblings.IndexOfByKey(this);
	return Index == INDEX_NONE ? INDEX_NONE : Index + 1;
}

bool UDialogueGraphNode_Branch::IsPathUnconditional() const
{
	const UDialogueGraphNode_Line* Target = GetTargetLine();
	return IsUnconditional() && (!Target || Target->IsUnconditional());
}

UDialogueGraphNode_Line* UDialogueGraphNode_Branch::GetTargetLine() const
{
	for (UDialogueGraphNode* Child : GetChildNodes())
	{
		if (UDialogueGraphNode_Line* Line = Cast<UDialogueGraphNode_Line>(Child))
		{
			return Line;
		}
	}
	return nullptr;
}

#undef LOCTEXT_NAMESPACE
// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueAsset.h"

#include "Dialogue/DialogueRequirements.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

// ---------------------------------------------------------------------------
// Option / start entry
 
EDialogueOptionState FDialogueOption::GetState(const FDialogueSystemContext& Context) const
{
	if (DialogueRequirements::AnyMet(BlockingRequirements, Context))
	{
		return EDialogueOptionState::Hidden;
	}
	if (!DialogueRequirements::AllMet(Requirements, Context))
	{
		return bShowWhenLocked ? EDialogueOptionState::Locked : EDialogueOptionState::Hidden;
	}
	
	return EDialogueOptionState::Available;
}
 
bool FDialogueStartEntry::IsAvailable(const FDialogueSystemContext& Context) const
{
	return !DialogueRequirements::AnyMet(BlockingRequirements, Context)
		&& DialogueRequirements::AllMet(Requirements, Context);
}

bool FDialogueNode::IsAvailable(const FDialogueSystemContext& Context) const
{
	return !DialogueRequirements::AnyMet(BlockingRequirements, Context)
		&& DialogueRequirements::AllMet(Requirements, Context);
}

bool FDialogueBranch::IsAvailable(const FDialogueSystemContext& Context) const
{
	return !DialogueRequirements::AnyMet(BlockingRequirements, Context)
		&& DialogueRequirements::AllMet(Requirements, Context);
}

// ---------------------------------------------------------------------------

// Asset
 
const FDialogueNode* UDialogueAsset::FindNode(FName NodeId) const
{
	if (NodeId.IsNone())
	{
		return nullptr;
	}
	
	return Nodes.FindByPredicate([NodeId](const FDialogueNode& Node) { return Node.NodeId == NodeId; });
}
 
FName UDialogueAsset::PickStartingNode(const FDialogueSystemContext& Context) const
{
	TArray<FName> Available;
	for (const FDialogueStartEntry& Entry : StartingNodes)
	{
		// Start musi przejsc warunki wpisu startowego ORAZ warunki samej kwestii
		const FDialogueNode* Node = FindNode(Entry.NodeId);
		if (!Node || !Entry.IsAvailable(Context) || !Node->IsAvailable(Context))
		{
			continue;
		}
 
		if (StartSelection == EDialogueStartSelection::FirstAvailable)
		{
			return Entry.NodeId;
		}
		Available.Add(Entry.NodeId);
	}
 
	return Available.IsEmpty() ? NAME_None : Available[FMath::RandRange(0, Available.Num() - 1)];
}

FName UDialogueAsset::PickNextNode(const TArray<FDialogueBranch>& Candidates, const FDialogueSystemContext& Context) const
{
	for (const FDialogueBranch& Branch : Candidates)
	{
		// None = kandydat "koniec rozmowy" - liczy sie tylko warunek galezi
		const FDialogueNode* Target = FindNode(Branch.NodeId);
		if (!Branch.NodeId.IsNone() && !Target)
		{
			continue; // nieistniejacy wezel to blad danych (IsDataValid)
		}

		// Warunki galezi (wezel Warunek) ORAZ warunki samej kwestii
		if (Branch.IsAvailable(Context) && (!Target || Target->IsAvailable(Context)))
		{
			return Branch.NodeId;
		}
	}
	return NAME_None;
}

TArray<FString> UDialogueAsset::GetNodeIdOptions() const
{
	TArray<FString> Result;
	Result.Add(TEXT("None"));
	for (const FDialogueNode& Node : Nodes)
	{
		if (!Node.NodeId.IsNone())
		{
			Result.Add(Node.NodeId.ToString());
		}
	}
	
	return Result;
}
 
#if WITH_EDITOR
 
EDataValidationResult UDialogueAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
 
	auto Error = [&](const FString& Message)
	{
		Context.AddError(FText::FromString(Message));
		Result = EDataValidationResult::Invalid;
	};
	auto Warning = [&](const FString& Message)
	{
		Context.AddWarning(FText::FromString(Message));
	};
	auto CheckRequirementList = [&](const TArray<FInstancedStruct>& List, const FString& Where)
	{
		for (const FInstancedStruct& Entry : List)
		{
			if (!Entry.IsValid())
			{
				Warning(FString::Printf(TEXT("%s: pusty wpis warunku (nie wybrano typu)."), *Where));
			}
		}
	};
 
	// ID wezlow
	TSet<FName> Ids;
	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const FName Id = Nodes[i].NodeId;
		if (Id.IsNone())
		{
			Error(FString::Printf(TEXT("Wezel [%d] nie ma NodeId."), i));
		}
		else if (Ids.Contains(Id))
		{
			Error(FString::Printf(TEXT("Zduplikowane NodeId '%s'."), *Id.ToString()));
		}
		Ids.Add(Id);
	}

	// Kandydaci po Continue / po wybraniu opcji
	auto CheckBranches = [&](const TArray<FDialogueBranch>& Branches, const FString& Owner)
	{
		for (int32 i = 0; i < Branches.Num(); ++i)
		{
			const FDialogueBranch& Branch = Branches[i];
			const FString Where = FString::Printf(TEXT("%s, kandydat [%d]"), *Owner, i);

			if (!Branch.NodeId.IsNone() && !Ids.Contains(Branch.NodeId))
			{
				Error(FString::Printf(TEXT("%s: NodeId '%s' nie istnieje."), *Where, *Branch.NodeId.ToString()));
			}
			const FDialogueNode* Target = FindNode(Branch.NodeId);
			const bool bUnconditional = Branch.IsUnconditional() && (!Target || Target->IsUnconditional());
			if (bUnconditional && i < Branches.Num() - 1)
			{
				Warning(Where + TEXT(": brak warunkow, wiec kandydaci ponizej nigdy nie zostana wybrani."));
			}
			CheckRequirementList(Branch.Requirements, Where);
			CheckRequirementList(Branch.BlockingRequirements, Where);
		}
	};
 
	// Starty
	if (StartingNodes.IsEmpty())
	{
		Error(TEXT("Brak StartingNodes - dialog nigdy sie nie rozpocznie."));
	}
	for (const FDialogueStartEntry& Entry : StartingNodes)
	{
		if (!Ids.Contains(Entry.NodeId))
		{
			Error(FString::Printf(TEXT("StartingNodes wskazuje na nieistniejacy wezel '%s'."), *Entry.NodeId.ToString()));
		}
		CheckRequirementList(Entry.Requirements, TEXT("Start ") + Entry.NodeId.ToString());
		CheckRequirementList(Entry.BlockingRequirements, TEXT("Start ") + Entry.NodeId.ToString());
	}
 
	// Polaczenia
	for (const FDialogueNode& Node : Nodes)
	{
		const FString NodeName = Node.NodeId.ToString();
 
		CheckRequirementList(Node.Requirements, FString::Printf(TEXT("Wezel '%s'"), *NodeName));
		CheckRequirementList(Node.BlockingRequirements, FString::Printf(TEXT("Wezel '%s'"), *NodeName));

		if (Node.Flow == EDialogueFlow::Continue)
		{
			CheckBranches(Node.NextNodes, FString::Printf(TEXT("Wezel '%s'"), *NodeName));
		}
 
		if (Node.Flow == EDialogueFlow::Choice)
		{
			if (Node.Options.IsEmpty())
			{
				Error(FString::Printf(TEXT("Wezel '%s' ma Flow=Choice, ale nie ma opcji."), *NodeName));
			}
 
			for (int32 i = 0; i < Node.Options.Num(); ++i)
			{
				const FDialogueOption& Option = Node.Options[i];
				const FString Where = FString::Printf(TEXT("Wezel '%s', opcja [%d]"), *NodeName, i);
 
				if (Option.Text.IsEmpty())
				{
					Warning(Where + TEXT(": pusty tekst opcji."));
				}
				CheckBranches(Option.NextNodes, Where);
				CheckRequirementList(Option.Requirements, Where);
				CheckRequirementList(Option.BlockingRequirements, Where);
 
				for (const TObjectPtr<UDialogueAction>& Action : Option.Actions)
				{
					if (!Action)
					{
						Warning(Where + TEXT(": pusty wpis w Actions (nie wybrano klasy akcji)."));
					}
				}
			}
		}
	}
 
	// Osiagalnosc
	TSet<FName> Reachable;
	TArray<FName> Stack;
	for (const FDialogueStartEntry& Entry : StartingNodes)
	{
		Stack.Add(Entry.NodeId);
	}
	while (!Stack.IsEmpty())
	{
		const FName Id = Stack.Pop();
		if (Id.IsNone() || Reachable.Contains(Id))
		{
			continue;
		}
		Reachable.Add(Id);
 
		if (const FDialogueNode* Node = FindNode(Id))
		{
			if (Node->Flow == EDialogueFlow::Continue)
			{
				for (const FDialogueBranch& Branch : Node->NextNodes)
				{
					Stack.Add(Branch.NodeId);
				}
			}
			else if (Node->Flow == EDialogueFlow::Choice)
			{
				for (const FDialogueOption& Option : Node->Options)
				{
					for (const FDialogueBranch& Branch : Option.NextNodes)
					{
						Stack.Add(Branch.NodeId);
					}
				}
			}
		}
	}
	for (const FDialogueNode& Node : Nodes)
	{
		if (!Node.NodeId.IsNone() && !Reachable.Contains(Node.NodeId))
		{
			Warning(FString::Printf(TEXT("Wezel '%s' jest nieosiagalny z zadnego startu."), *Node.NodeId.ToString()));
		}
	}
 
	if (Result != EDataValidationResult::Invalid)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}
 
#endif
#include "DialogueGraphCompiler.h"

#include "Dialogue/DialogueAsset.h"
#include "Dialogue/DialogueAction.h"
#include "DialogueGraph.h"
#include "DialogueGraphNodes.h"
#include "DialogueGraphSchema.h"
#include "EdGraph/EdGraphPin.h"
#include "Logging/TokenizedMessage.h"
#include "UObject/UnrealType.h"

namespace DialogueCompilerPrivate
{
	/**
	 * FInstancedStruct kopiuje tylko wskazniki do obiektow "Instanced" (np. UDialogueCondition
	 * w Custom Requirement). Obiekty z grafu sa editor-only, wiec dla danych runtime
	 * robimy ich kopie z Outerem = asset.
	 */
	void DuplicateInstancedObjects(const UStruct* Struct, void* Data, UObject* NewOuter)
	{
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			FProperty* Property = *It;

			if (FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
			{
				if (!ObjectProperty->HasAnyPropertyFlags(CPF_InstancedReference))
				{
					continue;
				}
				for (int32 Index = 0; Index < ObjectProperty->ArrayDim; ++Index)
				{
					void* ValuePtr = ObjectProperty->ContainerPtrToValuePtr<void>(Data, Index);
					if (UObject* Object = ObjectProperty->GetObjectPropertyValue(ValuePtr))
					{
						ObjectProperty->SetObjectPropertyValue(ValuePtr, DuplicateObject<UObject>(Object, NewOuter));
					}
				}
			}
			else if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				FObjectProperty* Inner = CastField<FObjectProperty>(ArrayProperty->Inner);
				if (!Inner || !Inner->HasAnyPropertyFlags(CPF_InstancedReference))
				{
					continue;
				}
				FScriptArrayHelper Helper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Data));
				for (int32 Index = 0; Index < Helper.Num(); ++Index)
				{
					void* ValuePtr = Helper.GetRawPtr(Index);
					if (UObject* Object = Inner->GetObjectPropertyValue(ValuePtr))
					{
						Inner->SetObjectPropertyValue(ValuePtr, DuplicateObject<UObject>(Object, NewOuter));
					}
				}
			}
			else if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
			{
				for (int32 Index = 0; Index < StructProperty->ArrayDim; ++Index)
				{
					DuplicateInstancedObjects(StructProperty->Struct, StructProperty->ContainerPtrToValuePtr<void>(Data, Index), NewOuter);
				}
			}
		}
	}

	TArray<FInstancedStruct> CopyRequirements(const TArray<FInstancedStruct>& Source, UObject* NewOuter)
	{
		TArray<FInstancedStruct> Result = Source;
		for (FInstancedStruct& Entry : Result)
		{
			if (const UScriptStruct* Struct = Entry.GetScriptStruct())
			{
				DuplicateInstancedObjects(Struct, Entry.GetMutableMemory(), NewOuter);
			}
		}
		return Result;
	}

	TArray<TObjectPtr<UDialogueAction>> CopyActions(const TArray<TObjectPtr<UDialogueAction>>& Source, UObject* NewOuter, bool bKeepEmpty)
	{
		TArray<TObjectPtr<UDialogueAction>> Result;
		for (const TObjectPtr<UDialogueAction>& Action : Source)
		{
			if (Action)
			{
				Result.Add(DuplicateObject<UDialogueAction>(Action, NewOuter));
			}
			else if (bKeepEmpty)
			{
				Result.Add(nullptr);
			}
		}
		return Result;
	}

	void AddMessage(UEdGraphNode* Node, EMessageSeverity::Type Severity, const FString& Message)
	{
		if (Node->bHasCompilerMessage)
		{
			// Wezel moze byc kompilowany kilka razy (np. opcja podpieta pod kilka kwestii)
			if (Node->ErrorMsg.Contains(Message))
			{
				return;
			}
			Node->ErrorMsg += TEXT("\n") + Message;
			Node->ErrorType = FMath::Min<int32>(Node->ErrorType, Severity); // mniejsza wartosc = powazniejszy problem
		}
		else
		{
			Node->ErrorMsg = Message;
			Node->ErrorType = Severity;
		}
		Node->bHasCompilerMessage = true;
	}

	void CheckRequirementEntries(UEdGraphNode* Node, const TArray<FInstancedStruct>& Requirements, const TCHAR* ListName)
	{
		for (const FInstancedStruct& Entry : Requirements)
		{
			if (!Entry.IsValid())
			{
				AddMessage(Node, EMessageSeverity::Warning, FString::Printf(TEXT("%s: pusty wpis (nie wybrano typu)."), ListName));
			}
		}
	}

	/**
	 * Dzieci wezla (Kwestie / Warunki) -> lista kandydatow runtime, w kolejnosci od gory.
	 * Wspolne dla Continue (Kwestia) i dla Opcji. Wymaga nadanych juz DialogueNodeId.
	 */
	TArray<FDialogueBranch> CompileCandidates(UDialogueGraphNode* From, UDialogueAsset* Asset)
	{
		TArray<FDialogueBranch> Result;
		const TArray<UDialogueGraphNode*> Candidates = From->GetCandidateChildren();

		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			FDialogueBranch& Branch = Result.AddDefaulted_GetRef();
			bool bUnconditional = true; // warunki Warunku i kwestii docelowej razem

			if (const UDialogueGraphNode_Line* ChildLine = Cast<UDialogueGraphNode_Line>(Candidates[Index]))
			{
				Branch.NodeId = ChildLine->DialogueNodeId; // warunki trzyma sama kwestia
				bUnconditional = ChildLine->IsUnconditional();
			}
			else if (const UDialogueGraphNode_Branch* BranchNode = Cast<UDialogueGraphNode_Branch>(Candidates[Index]))
			{
				const UDialogueGraphNode_Line* Target = BranchNode->GetTargetLine();
				Branch.NodeId = Target ? Target->DialogueNodeId : NAME_None;
				Branch.Requirements = CopyRequirements(BranchNode->Requirements, Asset);
				Branch.BlockingRequirements = CopyRequirements(BranchNode->BlockingRequirements, Asset);
				bUnconditional = BranchNode->IsPathUnconditional();
			}

			if (bUnconditional && Index < Candidates.Num() - 1)
			{
				AddMessage(From, EMessageSeverity::Warning, FString::Printf(
					TEXT("Kandydat nr %d ('%s') nie ma warunkow - kandydaci ponizej nigdy nie zostana wybrani."),
					Index + 1, Branch.NodeId.IsNone() ? TEXT("koniec rozmowy") : *Branch.NodeId.ToString()));
			}
		}
		return Result;
	}

	template <typename TNode>
	TArray<TNode*> FilterNodes(const TArray<UDialogueGraphNode*>& Nodes)
	{
		TArray<TNode*> Result;
		for (UDialogueGraphNode* Node : Nodes)
		{
			if (TNode* Typed = Cast<TNode>(Node))
			{
				Result.Add(Typed);
			}
		}
		return Result;
	}
}

// ---------------------------------------------------------------------------

UDialogueGraph* FDialogueGraphCompiler::EnsureGraph(UDialogueAsset* Asset)
{
	if (!Asset)
	{
		return nullptr;
	}
	if (UDialogueGraph* Existing = Cast<UDialogueGraph>(Asset->EdGraph))
	{
		return Existing;
	}

	UDialogueGraph* Graph = NewObject<UDialogueGraph>(Asset, NAME_None, RF_Transactional);
	Graph->Schema = UDialogueGraphSchema::StaticClass();
	Asset->EdGraph = Graph;

	if (!Asset->Nodes.IsEmpty())
	{
		BuildGraphFromRuntimeData(Asset, Graph);
	}
	else
	{
		Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
	}

	Compile(Asset);
	Asset->MarkPackageDirty();
	return Graph;
}

bool FDialogueGraphCompiler::Compile(UDialogueAsset* Asset)
{
	using namespace DialogueCompilerPrivate;

	UDialogueGraph* Graph = Asset ? Cast<UDialogueGraph>(Asset->EdGraph) : nullptr;
	if (!Graph)
	{
		return false;
	}

	TArray<UDialogueGraphNode_Start*> Starts;
	TArray<UDialogueGraphNode_Line*> Lines;
	TArray<UDialogueGraphNode_Option*> Options;
	TArray<UDialogueGraphNode_Branch*> Branches;
	Graph->GetNodesOfClass(Starts);
	Graph->GetNodesOfClass(Lines);
	Graph->GetNodesOfClass(Options);
	Graph->GetNodesOfClass(Branches);

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node)
		{
			Node->bHasCompilerMessage = false;
			Node->ErrorMsg.Reset();
			Node->ErrorType = EMessageSeverity::Info;
		}
	}

	// --- 1. Unikalne ID kwestii -------------------------------------------
	TSet<FName> ExplicitIds;
	for (const UDialogueGraphNode_Line* Line : Lines)
	{
		if (!Line->DialogueNodeId.IsNone())
		{
			ExplicitIds.Add(Line->DialogueNodeId);
		}
	}

	TSet<FName> UsedIds;
	int32 Counter = 1;
	for (UDialogueGraphNode_Line* Line : Lines)
	{
		if (Line->DialogueNodeId.IsNone() || UsedIds.Contains(Line->DialogueNodeId))
		{
			FName Candidate;
			do
			{
				Candidate = FName(*FString::Printf(TEXT("Node_%d"), Counter++));
			}
			while (UsedIds.Contains(Candidate) || ExplicitIds.Contains(Candidate));

			Line->DialogueNodeId = Candidate;
		}
		UsedIds.Add(Line->DialogueNodeId);
	}

	// --- 2. Kwestie --------------------------------------------------------
	TArray<FDialogueNode> NewNodes;
	NewNodes.Reserve(Lines.Num());

	for (UDialogueGraphNode_Line* Line : Lines)
	{
		FDialogueNode& Out = NewNodes.AddDefaulted_GetRef();
		Out.NodeId = Line->DialogueNodeId;
		Out.SpeakerName = Line->SpeakerName;
		Out.Text = Line->Text;
		Out.Voice = Line->Voice;

		if (Line->Text.IsEmpty())
		{
			AddMessage(Line, EMessageSeverity::Warning, TEXT("Pusty tekst kwestii."));
		}

		CheckRequirementEntries(Line, Line->Requirements, TEXT("Requirements"));
		CheckRequirementEntries(Line, Line->BlockingRequirements, TEXT("BlockingRequirements"));
		Out.Requirements = CopyRequirements(Line->Requirements, Asset);
		Out.BlockingRequirements = CopyRequirements(Line->BlockingRequirements, Asset);

		const TArray<UDialogueGraphNode_Option*> ChildOptions = FilterNodes<UDialogueGraphNode_Option>(Line->GetChildNodes());
		const bool bHasCandidates = !Line->GetCandidateChildren().IsEmpty();

		if (!ChildOptions.IsEmpty())
		{
			if (bHasCandidates)
			{
				AddMessage(Line, EMessageSeverity::Error, TEXT("Kwestia prowadzi jednoczesnie do opcji i do kwestii / warunkow. Zostaw jedno."));
			}

			Out.Flow = EDialogueFlow::Choice;
			Out.ChoiceTimeLimit = Line->ChoiceTimeLimit;
			for (UDialogueGraphNode_Option* OptionNode : ChildOptions)
			{
				if (OptionNode->bTimeoutChoice)
				{
					if (Out.TimeoutOption == INDEX_NONE)
					{
						Out.TimeoutOption = Out.Options.Num();
					}
					else
					{
						AddMessage(OptionNode, EMessageSeverity::Warning, TEXT("Kilka opcji z On Timeout - uzyta zostanie pierwsza od gory."));
					}
				}

				FDialogueOption& Option = Out.Options.AddDefaulted_GetRef();
				Option.Text = OptionNode->Text;
				Option.NextNodes = CompileCandidates(OptionNode, Asset);
				Option.Requirements = CopyRequirements(OptionNode->Requirements, Asset);
				Option.BlockingRequirements = CopyRequirements(OptionNode->BlockingRequirements, Asset);
				Option.bShowWhenLocked = OptionNode->bShowWhenLocked;
				Option.Actions = CopyActions(OptionNode->Actions, Asset, /*bKeepEmpty*/ false);
			}
		}
		else if (bHasCandidates)
		{
			// Kandydaci w kolejnosci od gory - w grze wygrywa pierwszy dostepny
			Out.Flow = EDialogueFlow::Continue;
			Out.NextNodes = CompileCandidates(Line, Asset);
		}
		else
		{
			Out.Flow = EDialogueFlow::End;
		}
	}

	// --- 3. Starty (kolejnosc = pozycja od gory) ---------------------------
	{
		TArray<UDialogueGraphNode*> SortedStarts(Starts);
		UDialogueGraphNode::SortByPosition(SortedStarts);
		Starts = FilterNodes<UDialogueGraphNode_Start>(SortedStarts);
	}

	TArray<FDialogueStartEntry> NewStarts;
	for (UDialogueGraphNode_Start* Start : Starts)
	{
		CheckRequirementEntries(Start, Start->Requirements, TEXT("Requirements"));
		CheckRequirementEntries(Start, Start->BlockingRequirements, TEXT("BlockingRequirements"));

		const UDialogueGraphNode_Line* Target = Start->GetTargetLine();
		if (!Target)
		{
			AddMessage(Start, EMessageSeverity::Error, TEXT("Start nie prowadzi do zadnej kwestii."));
			continue;
		}

		FDialogueStartEntry& Entry = NewStarts.AddDefaulted_GetRef();
		Entry.NodeId = Target->DialogueNodeId;
		Entry.Requirements = CopyRequirements(Start->Requirements, Asset);
		Entry.BlockingRequirements = CopyRequirements(Start->BlockingRequirements, Asset);
	}

	// --- 4. Sprawdzenia opcji ---------------------------------------------
	for (UDialogueGraphNode_Option* OptionNode : Options)
	{
		if (OptionNode->GetParentNodes().IsEmpty())
		{
			AddMessage(OptionNode, EMessageSeverity::Warning, TEXT("Opcja nie jest podpieta pod zadna kwestie - nie trafi do gry."));
		}
		if (OptionNode->Text.IsEmpty())
		{
			AddMessage(OptionNode, EMessageSeverity::Warning, TEXT("Pusty tekst opcji."));
		}
		CheckRequirementEntries(OptionNode, OptionNode->Requirements, TEXT("Requirements"));
		CheckRequirementEntries(OptionNode, OptionNode->BlockingRequirements, TEXT("BlockingRequirements"));
		for (const TObjectPtr<UDialogueAction>& Action : OptionNode->Actions)
		{
			if (!Action)
			{
				AddMessage(OptionNode, EMessageSeverity::Warning, TEXT("Actions: pusty wpis (nie wybrano klasy akcji)."));
			}
		}
	}

	// --- 4b. Sprawdzenia warunkow (Branch) --------------------------------
	for (UDialogueGraphNode_Branch* BranchNode : Branches)
	{
		if (BranchNode->GetParentNodes().IsEmpty())
		{
			AddMessage(BranchNode, EMessageSeverity::Warning, TEXT("Warunek nie jest podpiety pod zadna kwestie ani opcje - nie trafi do gry."));
		}
		CheckRequirementEntries(BranchNode, BranchNode->Requirements, TEXT("Requirements"));
		CheckRequirementEntries(BranchNode, BranchNode->BlockingRequirements, TEXT("BlockingRequirements"));
	}

	// --- 5. Osiagalnosc ---------------------------------------------------
	TSet<const UDialogueGraphNode*> Reachable;
	TArray<const UDialogueGraphNode*> Stack;
	for (const UDialogueGraphNode_Start* Start : Starts)
	{
		Stack.Add(Start);
	}
	while (!Stack.IsEmpty())
	{
		const UDialogueGraphNode* Node = Stack.Pop();
		if (!Node || Reachable.Contains(Node))
		{
			continue;
		}
		Reachable.Add(Node);
		for (const UDialogueGraphNode* Child : Node->GetChildNodes())
		{
			Stack.Add(Child);
		}
	}
	for (UDialogueGraphNode_Line* Line : Lines)
	{
		if (!Reachable.Contains(Line))
		{
			AddMessage(Line, EMessageSeverity::Warning, TEXT("Kwestia nieosiagalna z zadnego startu."));
		}
	}

	// --- 6. Zapis do assetu -----------------------------------------------
	// Bez Asset->Modify(): dane runtime sa pochodna grafu, a undo/redo i tak przelicza je od nowa.
	Asset->Nodes = MoveTemp(NewNodes);
	Asset->StartingNodes = MoveTemp(NewStarts);

	bool bHasErrors = false;
	for (const UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node && Node->bHasCompilerMessage && Node->ErrorType <= EMessageSeverity::Error)
		{
			bHasErrors = true;
		}
	}
	return !bHasErrors;
}

void FDialogueGraphCompiler::BuildGraphFromRuntimeData(UDialogueAsset* Asset, UDialogueGraph* Graph)
{
	using namespace DialogueCompilerPrivate;

	constexpr int32 StartX = -450;
	constexpr int32 ColumnWidth = 900;
	constexpr int32 OptionOffsetX = 420;
	constexpr int32 LineSpacingY = 240;
	constexpr int32 OptionSpacingY = 170;

	// --- Glebokosc kazdej kwestii (BFS od startow) ---
	TMap<FName, int32> Depth;
	TArray<FName> Order;
	TArray<FName> Queue;
	for (const FDialogueStartEntry& Entry : Asset->StartingNodes)
	{
		if (Asset->FindNode(Entry.NodeId) && !Depth.Contains(Entry.NodeId))
		{
			Depth.Add(Entry.NodeId, 0);
			Queue.Add(Entry.NodeId);
		}
	}
	for (int32 QueueIndex = 0; QueueIndex < Queue.Num(); ++QueueIndex)
	{
		const FName Id = Queue[QueueIndex];
		Order.Add(Id);
		const FDialogueNode* Node = Asset->FindNode(Id);
		const int32 NextDepth = Depth[Id] + 1;

		TArray<FName> Next;
		if (Node->Flow == EDialogueFlow::Continue)
		{
			for (const FDialogueBranch& Branch : Node->NextNodes)
			{
				Next.Add(Branch.NodeId);
			}
		}
		else if (Node->Flow == EDialogueFlow::Choice)
		{
			for (const FDialogueOption& Option : Node->Options)
			{
				for (const FDialogueBranch& Branch : Option.NextNodes)
				{
					Next.Add(Branch.NodeId);
				}
			}
		}
		for (const FName& NextId : Next)
		{
			if (Asset->FindNode(NextId) && !Depth.Contains(NextId))
			{
				Depth.Add(NextId, NextDepth);
				Queue.Add(NextId);
			}
		}
	}
	int32 MaxDepth = 0;
	for (const TPair<FName, int32>& Pair : Depth)
	{
		MaxDepth = FMath::Max(MaxDepth, Pair.Value);
	}
	for (const FDialogueNode& Node : Asset->Nodes)
	{
		if (!Depth.Contains(Node.NodeId))
		{
			Depth.Add(Node.NodeId, MaxDepth + 1); // nieosiagalne - osobna kolumna na koncu
			Order.Add(Node.NodeId);
		}
	}

	// --- Tworzenie wezlow ---
	TMap<FName, UDialogueGraphNode_Line*> LineById;
	TMap<int32, int32> NextYInColumn;
	TArray<TPair<UDialogueGraphNode*, FName>> PendingLinks;

	// Kandydaci (Continue albo po opcji). Jeden bez warunkow -> bezposrednie polaczenie.
	// W pozostalych przypadkach wezly Warunku ulozone od gory w kolejnosci priorytetu
	// (bo kolejnosc = pozycja Y). Zwraca dolna krawedz zajetego obszaru.
	auto SpawnCandidates = [&](UDialogueGraphNode* From, const TArray<FDialogueBranch>& Candidates, int32 BranchX, int32 TopY)
	{
		int32 Bottom = TopY;
		if (Candidates.Num() == 1 && Candidates[0].IsUnconditional())
		{
			PendingLinks.Emplace(From, Candidates[0].NodeId);
			return Bottom;
		}

		for (int32 Index = 0; Index < Candidates.Num(); ++Index)
		{
			const FDialogueBranch& SourceBranch = Candidates[Index];
			const int32 BranchY = TopY + Index * OptionSpacingY;

			UDialogueGraphNode_Branch* BranchNode = UDialogueGraph::SpawnNode<UDialogueGraphNode_Branch>(*Graph, BranchX, BranchY);
			BranchNode->Requirements = CopyRequirements(SourceBranch.Requirements, BranchNode);
			BranchNode->BlockingRequirements = CopyRequirements(SourceBranch.BlockingRequirements, BranchNode);

			From->GetOutputPin()->MakeLinkTo(BranchNode->GetInputPin());
			PendingLinks.Emplace(BranchNode, SourceBranch.NodeId);

			Bottom = FMath::Max(Bottom, BranchY + OptionSpacingY + 40);
		}
		return Bottom;
	};

	for (const FName& Id : Order)
	{
		const FDialogueNode* Source = Asset->FindNode(Id);
		if (!Source || LineById.Contains(Id))
		{
			continue;
		}

		const int32 Column = Depth[Id];
		const int32 X = Column * ColumnWidth;
		int32& NextY = NextYInColumn.FindOrAdd(Column);
		const int32 Y = NextY;

		UDialogueGraphNode_Line* Line = UDialogueGraph::SpawnNode<UDialogueGraphNode_Line>(*Graph, X, Y);
		Line->DialogueNodeId = Source->NodeId;
		Line->SpeakerName = Source->SpeakerName;
		Line->Text = Source->Text;
		Line->Voice = Source->Voice;
		Line->ChoiceTimeLimit = Source->ChoiceTimeLimit;
		Line->Requirements = CopyRequirements(Source->Requirements, Line);
		Line->BlockingRequirements = CopyRequirements(Source->BlockingRequirements, Line);
		LineById.Add(Id, Line);

		int32 BlockBottom = Y + LineSpacingY;

		if (Source->Flow == EDialogueFlow::Choice)
		{
			int32 OptionY = Y;
			for (int32 Index = 0; Index < Source->Options.Num(); ++Index)
			{
				const FDialogueOption& SourceOption = Source->Options[Index];

				UDialogueGraphNode_Option* OptionNode = UDialogueGraph::SpawnNode<UDialogueGraphNode_Option>(*Graph, X + OptionOffsetX, OptionY);
				OptionNode->Text = SourceOption.Text;
				OptionNode->Requirements = CopyRequirements(SourceOption.Requirements, OptionNode);
				OptionNode->BlockingRequirements = CopyRequirements(SourceOption.BlockingRequirements, OptionNode);
				OptionNode->bShowWhenLocked = SourceOption.bShowWhenLocked;
				OptionNode->bTimeoutChoice = Index == Source->TimeoutOption;
				OptionNode->Actions = CopyActions(SourceOption.Actions, OptionNode, /*bKeepEmpty*/ true);

				Line->GetOutputPin()->MakeLinkTo(OptionNode->GetInputPin());
				const int32 CandidatesBottom = SpawnCandidates(OptionNode, SourceOption.NextNodes, X + OptionOffsetX + 380, OptionY);

				BlockBottom = FMath::Max3(BlockBottom, OptionY + OptionSpacingY + 40, CandidatesBottom);
				OptionY = FMath::Max(OptionY + OptionSpacingY, CandidatesBottom); // nastepna opcja ponizej warunkow tej
			}
		}
		else if (Source->Flow == EDialogueFlow::Continue)
		{
			BlockBottom = FMath::Max(BlockBottom, SpawnCandidates(Line, Source->NextNodes, X + OptionOffsetX, Y));
		}

		NextY = BlockBottom;
	}

	for (const TPair<UDialogueGraphNode*, FName>& Link : PendingLinks)
	{
		if (UDialogueGraphNode_Line** Target = LineById.Find(Link.Value))
		{
			Link.Key->GetOutputPin()->MakeLinkTo((*Target)->GetInputPin());
		}
	}

	// --- Starty ---
	for (int32 Index = 0; Index < Asset->StartingNodes.Num(); ++Index)
	{
		const FDialogueStartEntry& Entry = Asset->StartingNodes[Index];

		UDialogueGraphNode_Start* Start = UDialogueGraph::SpawnNode<UDialogueGraphNode_Start>(*Graph, StartX, Index * 200);
		Start->Requirements = CopyRequirements(Entry.Requirements, Start);
		Start->BlockingRequirements = CopyRequirements(Entry.BlockingRequirements, Start);

		if (UDialogueGraphNode_Line** Target = LineById.Find(Entry.NodeId))
		{
			Start->GetOutputPin()->MakeLinkTo((*Target)->GetInputPin());
		}
	}
}
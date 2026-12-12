// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueComponent.h"

#include "Dialogue/DialogueAction.h"
#include "Dialogue/DialogueAsset.h"
#include "Dialogue/DialogueRequirements.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogDialogue, Log, All);

UDialogueComponent::UDialogueComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UDialogueComponent::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(false);
}

bool UDialogueComponent::StartDialogue(APlayerController* PlayerController)
{
	if (!Dialogue)
	{
		UE_LOG(LogDialogue, Warning, TEXT("%s: brak przypisanego DialogueAsset."), *GetNameSafe(GetOwner()));
		return false;
	}

	if (IsInDialogue())
	{
		EndDialogue();
	}

	ActiveDialogue = Dialogue;
	ActivePC = PlayerController;
	ActivePlayer = PlayerController ? PlayerController->GetPawn() : nullptr;

	const FName StartId = Dialogue->PickStartingNode(MakeContext());
	if (StartId.IsNone())
	{
		ActiveDialogue = nullptr;
		ActivePC.Reset();
		ActivePlayer.Reset();
		return false;
	}

	OnDialogueStarted.Broadcast();
	EnterNode(StartId);
	return true;
}

void UDialogueComponent::EnterNode(FName NodeId)
{
	if (!ActiveDialogue)
		return;
 
	if (NodeId.IsNone())
	{
		EndDialogue();
		return;
	}
 
	const FDialogueNode* Node = ActiveDialogue->FindNode(NodeId);
	if (!Node)
	{
		UE_LOG(LogDialogue, Warning, TEXT("%s: wezel '%s' nie istnieje - koncze dialog."), *GetNameSafe(ActiveDialogue), *NodeId.ToString());
		EndDialogue();
		return;
	}
 
	CurrentNodeId = NodeId;
	CurrentOptions.Reset();
 
	if (Node->Flow == EDialogueFlow::Choice)
	{
		const FDialogueSystemContext Context = MakeContext();
		for (int32 i = 0; i < Node->Options.Num(); ++i)
		{
			const EDialogueOptionState State = Node->Options[i].GetState(Context);
			if (State == EDialogueOptionState::Hidden)
			{
				continue;
			}
 
			FDialogueOptionView& View = CurrentOptions.AddDefaulted_GetRef();
			View.OptionIndex = i;
			View.Text = Node->Options[i].Text;
			View.bLocked = (State == EDialogueOptionState::Locked);
		}
	}
 
	OnNodeEntered.Broadcast(*Node, CurrentOptions);
}

void UDialogueComponent::Continue()
{
	const FDialogueNode* Node = FindCurrentNode();
	if (!Node)
	{
		return;
	}
 
	if (Node->Flow == EDialogueFlow::Continue)
	{
		// Pierwszy dostepny kandydat od gory. NAME_None -> EnterNode konczy dialog
		EnterNode(ActiveDialogue->PickNextNode(Node->NextNodes, MakeContext()));
		return;
	}
 
	if (Node->Flow == EDialogueFlow::Choice && HasSelectableOption())
	{
		UE_LOG(LogDialogue, Verbose, TEXT("Continue() na wezle z opcjami - uzyj SelectOption()."));
		return;
	}
	
	EndDialogue();
}

bool UDialogueComponent::SelectOption(int32 OptionIndex)
{
	const FDialogueNode* Node = FindCurrentNode();
	if (!Node || Node->Flow != EDialogueFlow::Choice || !Node->Options.IsValidIndex(OptionIndex))
	{
		return false;
	}
 
	const FDialogueOptionView* View = CurrentOptions.FindByPredicate(
		[OptionIndex](const FDialogueOptionView& V) { return V.OptionIndex == OptionIndex; });
	if (!View || View->bLocked)
	{
		return false;
	}
 
	const FDialogueOption& Option = Node->Options[OptionIndex];
	// Kopia - kandydatow wybieramy dopiero po akcjach (moga zmienic stan, np. dodac tag)
	const TArray<FDialogueBranch> Candidates = Option.NextNodes;
	const FName SelectedNodeId = CurrentNodeId;
	UDialogueAsset* DialogueBeforeActions = ActiveDialogue;
 
	OnOptionSelected.Broadcast(SelectedNodeId, OptionIndex);
 
	// Akcje
	const FDialogueSystemContext Context = MakeContext();
	UWorld* World = GetWorld();
	const TArray<TObjectPtr<UDialogueAction>> Actions = Option.Actions;
	for (UDialogueAction* Action : Actions)
	{
		if (Action)
		{
			Action->Run(Context.PlayerController, Context.Speaker, World);
		}
	}
 
	// Akcja mogla zakonczyc dialog albo odpalic inny - wtedy nie idziemy dalej.
	if (ActiveDialogue != DialogueBeforeActions || CurrentNodeId != SelectedNodeId)
	{
		return true;
	}
 
	// Pierwszy dostepny kandydat od gory. NAME_None -> EnterNode konczy dialog
	EnterNode(ActiveDialogue->PickNextNode(Candidates, MakeContext()));
	return true;
}

void UDialogueComponent::EndDialogue()
{
	if (!ActiveDialogue)
	{
		return;
	}
 
	ActiveDialogue = nullptr;
	ActivePlayer.Reset();
	ActivePC.Reset();
	CurrentNodeId = NAME_None;
	CurrentOptions.Reset();
 
	OnDialogueEnded.Broadcast();
}

bool UDialogueComponent::WillEndOnContinue() const
{
	const FDialogueNode* Node = FindCurrentNode();
	if (!Node)
	{
		return true;
	}
 
	switch (Node->Flow)
	{
		case EDialogueFlow::Continue: return ActiveDialogue->FindNode(ActiveDialogue->PickNextNode(Node->NextNodes, MakeContext())) == nullptr;
		case EDialogueFlow::Choice:   return !HasSelectableOption();
		default:                      return true;
	}
}

bool UDialogueComponent::GetCurrentNode(FDialogueNode& OutNode) const
{
	if (const FDialogueNode* Node = FindCurrentNode())
	{
		OutNode = *Node;
		return true;
	}
	
	return false;
}

FDialogueSystemContext UDialogueComponent::MakeContext() const
{
	FDialogueSystemContext Context;
	Context.Player = ActivePlayer.Get();
	Context.PlayerController = ActivePC.Get();
	Context.Speaker = GetOwner();
	return Context;
}

const FDialogueNode* UDialogueComponent::FindCurrentNode() const
{
	return ActiveDialogue ? ActiveDialogue->FindNode(CurrentNodeId) : nullptr;
}

FText UDialogueComponent::GetSpeakerNameFor(const FDialogueNode& Node) const
{
	return Node.SpeakerName.IsEmpty() ? SpeakerName : Node.SpeakerName;
}

bool UDialogueComponent::HasSelectableOption() const
{
	return CurrentOptions.ContainsByPredicate([](const FDialogueOptionView& V) { return !V.bLocked; });
}
// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/UI/DialogueMainWidget.h"

#include "Dialogue/DialogueAsset.h"
#include "Dialogue/DialogueComponent.h"
#include "GameFramework/PlayerController.h"

void UDialogueMainWidget::SetDialogue(UDialogueComponent* InDialogue)
{
	Unbind();
	Dialogue = InDialogue;
	if (!InDialogue) return;

	InDialogue->OnNodeEntered.AddUniqueDynamic(this, &ThisClass::HandleNodeEntered);
	InDialogue->OnDialogueEnded.AddUniqueDynamic(this, &ThisClass::HandleDialogueEnded);

	FDialogueNode Node;
	if (InDialogue->GetCurrentNode(Node))
	{
		NativeShowNode(Node, InDialogue->GetCurrentOptions());
	}
}

void UDialogueMainWidget::HandleNodeEntered(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options)
{
	NativeShowNode(Node, Options);
}

void UDialogueMainWidget::NativeShowNode(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options)
{
	BP_ShowNode(Node, Options);
}

void UDialogueMainWidget::HandleDialogueEnded()
{
	Unbind();
	DeactivateWidget();
}

void UDialogueMainWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	if (bManageInputMode)
	{
		ApplyDialogueInput();
	}
}

void UDialogueMainWidget::NativeOnDeactivated()
{
	if (UDialogueComponent* D = Dialogue.Get())
	{
		Unbind();
		D->EndDialogue();
	}

	RestoreGameInput();

	Super::NativeOnDeactivated();

	if (bRemoveFromParentOnDeactivated)
	{
		RemoveFromParent();
	}
}

void UDialogueMainWidget::RequestContinue()
{
	if (auto* D = Dialogue.Get()) D->Continue();
}

void UDialogueMainWidget::RequestSelectOption(int32 Idx)
{
	if (auto* D = Dialogue.Get()) D->SelectOption(Idx);
}

void UDialogueMainWidget::Unbind()
{
	if (UDialogueComponent* D = Dialogue.Get())
	{
		D->OnNodeEntered.RemoveDynamic(this, &ThisClass::HandleNodeEntered);
		D->OnDialogueEnded.RemoveDynamic(this, &ThisClass::HandleDialogueEnded);
	}

	Dialogue.Reset();
}

void UDialogueMainWidget::ApplyDialogueInput()
{
	APlayerController* PC = GetOwningPlayer();
	if (!PC || bInputApplied)
	{
		return;
	}

	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(TakeWidget());
	PC->SetInputMode(InputMode);
	PC->SetShowMouseCursor(true);
	bInputApplied = true;
}

void UDialogueMainWidget::RestoreGameInput()
{
	if (!bInputApplied)
	{
		return;
	}
	bInputApplied = false;

	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorHUDWidget.h"
#include "InventoryComponent.h"
#include "InteractionComponent.h"
#include "InteractableInterface.h"
#include "ItemBase.h"
#include "JournalComponent.h"
#include "HidingComponent.h"
#include "NoteItem.h"
#include "QuestManagerComponent.h"

void UHorrorHUDWidget::SetupInventory(UInventoryComponent* InInventory)
{
	if (Inventory == InInventory)
	{
		return;
	}

	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleInventoryChanged);
		Inventory->OnEquippedChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleEquippedChanged);
	}

	Inventory = InInventory;

	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UHorrorHUDWidget::HandleInventoryChanged);
		Inventory->OnEquippedChanged.AddDynamic(this, &UHorrorHUDWidget::HandleEquippedChanged);

		// push the current state so the widget starts in sync
		HandleInventoryChanged();
		HandleEquippedChanged(EItemEquipHand::Right, Inventory->GetEquippedItem(EItemEquipHand::Right));
		HandleEquippedChanged(EItemEquipHand::Left, Inventory->GetEquippedItem(EItemEquipHand::Left));
	}
}

void UHorrorHUDWidget::SetupInteraction(UInteractionComponent* InInteraction)
{
	if (Interaction == InInteraction)
	{
		return;
	}

	if (Interaction)
	{
		Interaction->OnFocusedItemChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleFocusedItemChanged);
		Interaction->OnFocusedInteractableChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleFocusedInteractableChanged);
		Interaction->OnInspectStateChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleInspectStateChanged);
		Interaction->OnReadingChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleReadingChanged);
	}

	Interaction = InInteraction;

	if (Interaction)
	{
		Interaction->OnFocusedItemChanged.AddDynamic(this, &UHorrorHUDWidget::HandleFocusedItemChanged);
		Interaction->OnFocusedInteractableChanged.AddDynamic(this, &UHorrorHUDWidget::HandleFocusedInteractableChanged);
		Interaction->OnInspectStateChanged.AddDynamic(this, &UHorrorHUDWidget::HandleInspectStateChanged);
		Interaction->OnReadingChanged.AddDynamic(this, &UHorrorHUDWidget::HandleReadingChanged);
	}

	RefreshPrompt();
}

void UHorrorHUDWidget::SetupQuests(UQuestManagerComponent* InQuestManager)
{
	if (QuestManager == InQuestManager)
	{
		return;
	}

	if (QuestManager)
	{
		QuestManager->OnQuestDataChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleQuestDataChanged);
	}

	QuestManager = InQuestManager;

	if (QuestManager)
	{
		QuestManager->OnQuestDataChanged.AddDynamic(this, &UHorrorHUDWidget::HandleQuestDataChanged);

		// push the current state so the widget starts in sync
		HandleQuestDataChanged();
	}
}

void UHorrorHUDWidget::SetupJournal(UJournalComponent* InJournal)
{
	if (Journal == InJournal)
	{
		return;
	}

	if (Journal)
	{
		Journal->OnJournalToggled.RemoveDynamic(this, &UHorrorHUDWidget::HandleJournalToggled);
		Journal->OnEntryAdded.RemoveDynamic(this, &UHorrorHUDWidget::HandleJournalEntryAdded);
	}

	Journal = InJournal;

	if (Journal)
	{
		Journal->OnJournalToggled.AddDynamic(this, &UHorrorHUDWidget::HandleJournalToggled);
		Journal->OnEntryAdded.AddDynamic(this, &UHorrorHUDWidget::HandleJournalEntryAdded);
	}
}

void UHorrorHUDWidget::SetupHiding(UHidingComponent* InHiding)
{
	if (Hiding == InHiding)
	{
		return;
	}

	if (Hiding)
	{
		Hiding->OnHiddenChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleHiddenChanged);
		Hiding->OnBreathChanged.RemoveDynamic(this, &UHorrorHUDWidget::HandleBreathChanged);
	}

	Hiding = InHiding;

	if (Hiding)
	{
		Hiding->OnHiddenChanged.AddDynamic(this, &UHorrorHUDWidget::HandleHiddenChanged);
		Hiding->OnBreathChanged.AddDynamic(this, &UHorrorHUDWidget::HandleBreathChanged);
	}
}

void UHorrorHUDWidget::NativeDestruct()
{
	SetupHiding(nullptr);
	SetupJournal(nullptr);
	SetupInteraction(nullptr);
	SetupInventory(nullptr);
	SetupQuests(nullptr);

	Super::NativeDestruct();
}

void UHorrorHUDWidget::RefreshPrompt()
{
	if (!Interaction || Interaction->IsInspecting())
	{
		BP_InteractionPromptChanged(false, FText::GetEmpty(), false);
		return;
	}

	if (const AItemBase* Item = Interaction->GetFocusedItem())
	{
		BP_InteractionPromptChanged(true, Item->GetDisplayName(), true);
		return;
	}

	AActor* Interactable = Interaction->GetFocusedInteractable();
	if (IsValid(Interactable))
	{
		// an empty text = no prompt box (the object stays focused and usable)
		const FText Text = IInteractableInterface::Execute_GetInteractionText(Interactable);
		BP_InteractionPromptChanged(!Text.IsEmpty(), Text, false);
		return;
	}

	BP_InteractionPromptChanged(false, FText::GetEmpty(), false);
}

void UHorrorHUDWidget::HandleFocusedItemChanged(AItemBase* Item)
{
	RefreshPrompt();
}

void UHorrorHUDWidget::HandleFocusedInteractableChanged(AActor* Interactable)
{
	RefreshPrompt();
}

void UHorrorHUDWidget::HandleInspectStateChanged(bool bInspecting)
{
	AItemBase* Item = (bInspecting && Interaction) ? Interaction->GetInspectedItem() : nullptr;

	BP_InspectionChanged(bInspecting, Item, Item && Item->CanBePickedUp());

	RefreshPrompt();
}

void UHorrorHUDWidget::HandleReadingChanged(bool bReading, ANoteItem* Note, int32 Page)
{
	if (bReading && Note)
	{
		BP_NoteReadingChanged(true, Note->GetNoteContent(), Page, Note->GetPageCount());
	}
	else
	{
		BP_NoteReadingChanged(false, FNoteContent(), 0, 0);
	}
}

void UHorrorHUDWidget::HandleJournalToggled(bool bOpen)
{
	BP_JournalToggled(bOpen, Journal ? Journal->GetEntries() : TArray<FJournalEntry>());
}

void UHorrorHUDWidget::HandleJournalEntryAdded(const FJournalEntry& Entry)
{
	BP_JournalEntryAdded(Entry);
}

void UHorrorHUDWidget::HandleHiddenChanged(bool bHidden)
{
	BP_HiddenChanged(bHidden);
}

void UHorrorHUDWidget::HandleBreathChanged(float Breath, bool bHoldingBreath)
{
	BP_BreathChanged(Breath, bHoldingBreath);
}

void UHorrorHUDWidget::HandleInventoryChanged()
{
	BP_InventoryChanged(Inventory ? Inventory->GetItems() : TArray<AItemBase*>());
}

void UHorrorHUDWidget::HandleEquippedChanged(EItemEquipHand Hand, AItemBase* Item)
{
	BP_EquippedChanged(Hand, Item);
}

void UHorrorHUDWidget::HandleQuestDataChanged()
{
	BP_QuestsChanged(QuestManager ? QuestManager->GetQuestViews(EQuestStatus::Active) : TArray<FQuestView>());
}

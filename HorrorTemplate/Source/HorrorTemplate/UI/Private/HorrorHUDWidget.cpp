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
#include "Engine/World.h"
#include "TimerManager.h"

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

	ClearPhoneBannerTimer();
	PhoneBannerQueue.Reset();
	ShownPhoneBanner = FHorrorHUDPhoneBanner();
	bPhoneBannerGap = false;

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

// ---------- phone banners (one slot, one queue)

void UHorrorHUDWidget::QueuePhoneMessage(const FText& Title, const FText& Text)
{
	// the same sender on screen: only the newest text, its time starts again
	if (ShownPhoneBanner.Kind == EHorrorHUDPhoneBanner::Message && ShownPhoneBanner.Title.EqualTo(Title))
	{
		FHorrorHUDPhoneBanner Updated = ShownPhoneBanner;
		Updated.Text = Text;
		ShowPhoneBanner(Updated);
		return;
	}

	// the same sender already waiting: keep its place, newest text
	for (FHorrorHUDPhoneBanner& Waiting : PhoneBannerQueue)
	{
		if (Waiting.Kind == EHorrorHUDPhoneBanner::Message && Waiting.Title.EqualTo(Title))
		{
			Waiting.Text = Text;
			return;
		}
	}

	FHorrorHUDPhoneBanner NewBanner;
	NewBanner.Kind = EHorrorHUDPhoneBanner::Message;
	NewBanner.Title = Title;
	NewBanner.Text = Text;
	EnqueuePhoneBanner(NewBanner);
}

void UHorrorHUDWidget::ShowIncomingCall(const FText& Caller, const FText& Status)
{
	if (ShownPhoneBanner.Kind == EHorrorHUDPhoneBanner::IncomingCall && ShownPhoneBanner.Title.EqualTo(Caller))
	{
		return;
	}

	// a ringing phone goes first; what it pushes away waits for its turn again
	if (ShownPhoneBanner.Kind == EHorrorHUDPhoneBanner::Message || ShownPhoneBanner.Kind == EHorrorHUDPhoneBanner::MissedCall)
	{
		PhoneBannerQueue.Insert(ShownPhoneBanner, 0);
	}

	HideShownPhoneBanner();
	bPhoneBannerGap = false;

	FHorrorHUDPhoneBanner IncomingBanner;
	IncomingBanner.Kind = EHorrorHUDPhoneBanner::IncomingCall;
	IncomingBanner.Title = Caller;
	IncomingBanner.Text = Status;
	ShowPhoneBanner(IncomingBanner);
}

void UHorrorHUDWidget::HideIncomingCall()
{
	if (ShownPhoneBanner.Kind != EHorrorHUDPhoneBanner::IncomingCall)
	{
		return;
	}

	HideShownPhoneBanner();
	ContinuePhoneBanners();
}

void UHorrorHUDWidget::QueueMissedCall(const FText& Caller, const FText& Status)
{
	FHorrorHUDPhoneBanner NewBanner;
	NewBanner.Kind = EHorrorHUDPhoneBanner::MissedCall;
	NewBanner.Title = Caller;
	NewBanner.Text = Status;
	EnqueuePhoneBanner(NewBanner);
}

void UHorrorHUDWidget::EnqueuePhoneBanner(const FHorrorHUDPhoneBanner& Banner)
{
	while (PhoneBannerQueue.Num() >= FMath::Max(MaxQueuedPhoneBanners, 1))
	{
		PhoneBannerQueue.RemoveAt(0);
	}
	PhoneBannerQueue.Add(Banner);

	if (ShownPhoneBanner.Kind == EHorrorHUDPhoneBanner::None && !bPhoneBannerGap)
	{
		ShowNextPhoneBanner();
	}
}

void UHorrorHUDWidget::ShowPhoneBanner(const FHorrorHUDPhoneBanner& Banner)
{
	ShownPhoneBanner = Banner;

	switch (Banner.Kind)
	{
	case EHorrorHUDPhoneBanner::Message:
		BP_PhoneNotification(Banner.Title, Banner.Text);
		SetPhoneBannerTimer(PhoneBannerTime);
		break;

	case EHorrorHUDPhoneBanner::IncomingCall:
		// stays while it rings
		ClearPhoneBannerTimer();
		BP_PhoneCall(Banner.Title, Banner.Text, true);
		break;

	case EHorrorHUDPhoneBanner::MissedCall:
		BP_PhoneCall(Banner.Title, Banner.Text, true);
		SetPhoneBannerTimer(MissedCallBannerTime);
		break;

	default:
		ShownPhoneBanner = FHorrorHUDPhoneBanner();
		break;
	}
}

void UHorrorHUDWidget::HideShownPhoneBanner()
{
	const EHorrorHUDPhoneBanner ShownKind = ShownPhoneBanner.Kind;
	ShownPhoneBanner = FHorrorHUDPhoneBanner();
	ClearPhoneBannerTimer();

	if (ShownKind == EHorrorHUDPhoneBanner::Message)
	{
		BP_HidePhoneNotification();
	}
	else if (ShownKind != EHorrorHUDPhoneBanner::None)
	{
		BP_PhoneCall(FText::GetEmpty(), FText::GetEmpty(), false);
	}
}

void UHorrorHUDWidget::ContinuePhoneBanners()
{
	if (PhoneBannerQueue.IsEmpty())
	{
		bPhoneBannerGap = false;
		return;
	}

	if (PhoneBannerGap > KINDA_SMALL_NUMBER)
	{
		bPhoneBannerGap = true;
		SetPhoneBannerTimer(PhoneBannerGap);
	}
	else
	{
		ShowNextPhoneBanner();
	}
}

void UHorrorHUDWidget::ShowNextPhoneBanner()
{
	bPhoneBannerGap = false;

	if (PhoneBannerQueue.IsEmpty())
	{
		return;
	}

	const FHorrorHUDPhoneBanner NextBanner = PhoneBannerQueue[0];
	PhoneBannerQueue.RemoveAt(0);
	ShowPhoneBanner(NextBanner);
}

void UHorrorHUDWidget::HandlePhoneBannerTimer()
{
	if (bPhoneBannerGap)
	{
		ShowNextPhoneBanner();
		return;
	}

	HideShownPhoneBanner();
	ContinuePhoneBanners();
}

void UHorrorHUDWidget::SetPhoneBannerTimer(float Seconds)
{
	// world time: a paused game keeps the banner up
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(PhoneBannerQueueTimer, this, &UHorrorHUDWidget::HandlePhoneBannerTimer, FMath::Max(Seconds, 0.05f), false);
	}
}

void UHorrorHUDWidget::ClearPhoneBannerTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhoneBannerQueueTimer);
	}
	PhoneBannerQueueTimer = FTimerHandle();
}

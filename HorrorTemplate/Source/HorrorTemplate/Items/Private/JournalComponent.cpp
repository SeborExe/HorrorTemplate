// Copyright Epic Games, Inc. All Rights Reserved.

#include "JournalComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InteractionComponent.h"
#include "NoteData.h"

bool UJournalComponent::AddEntry(UNoteData* Note)
{
	if (!Note || HasEntry(Note))
	{
		return false;
	}

	FJournalEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Id = FName(*Note->GetPathName());
	Entry.NoteData = Note;
	Entry.Content = Note->Content;

	OnEntryAdded.Broadcast(Entry);
	return true;
}

bool UJournalComponent::HasEntry(const UNoteData* Note) const
{
	if (!Note)
	{
		return false;
	}

	const FName Id(*Note->GetPathName());
	return Entries.ContainsByPredicate([Id](const FJournalEntry& Entry) { return Entry.Id == Id; });
}

void UJournalComponent::OnSaveDataLoaded_Implementation()
{
	// the saved copy is only a fallback: the asset may have been edited since (or the asset is gone)
	for (FJournalEntry& Entry : Entries)
	{
		if (const UNoteData* Note = Entry.NoteData.LoadSynchronous())
		{
			Entry.Content = Note->Content;
		}
	}
}

void UJournalComponent::ToggleJournal()
{
	if (bOpen)
	{
		CloseJournal();
	}
	else
	{
		OpenJournal();
	}
}

void UJournalComponent::OpenJournal()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (bOpen || !PlayerController)
	{
		return;
	}

	UInteractionComponent* Interaction = nullptr;
	if (const APawn* Pawn = PlayerController->GetPawn())
	{
		Interaction = Pawn->FindComponentByClass<UInteractionComponent>();
	}

	// not over an inspected item, and not during a scripted scene that blocked interaction
	if (Interaction && (Interaction->IsInspecting() || Interaction->IsInteractionBlocked()))
	{
		return;
	}

	bOpen = true;
	MarkAllSeen();

	// stacked engine locks, so they combine with scene locks and forced looks
	PlayerController->SetIgnoreLookInput(true);
	PlayerController->SetIgnoreMoveInput(true);

	if (Interaction)
	{
		Interaction->SetInteractionBlocked(true);
		BlockedInteraction = Interaction;
	}

	// keys still reach the game (J / Esc close it); the mouse clicks the journal widget
	PlayerController->SetShowMouseCursor(true);
	PlayerController->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));

	OnJournalToggled.Broadcast(true);
}

void UJournalComponent::CloseJournal()
{
	if (!bOpen)
	{
		return;
	}

	bOpen = false;

	if (APlayerController* PlayerController = Cast<APlayerController>(GetOwner()))
	{
		PlayerController->SetIgnoreLookInput(false);
		PlayerController->SetIgnoreMoveInput(false);
		PlayerController->SetShowMouseCursor(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
	}

	if (UInteractionComponent* Interaction = BlockedInteraction.Get())
	{
		Interaction->SetInteractionBlocked(false);
	}
	BlockedInteraction.Reset();

	OnJournalToggled.Broadcast(false);
}

void UJournalComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseJournal();

	Super::EndPlay(EndPlayReason);
}

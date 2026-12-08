// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NoteTypes.h"
#include "SaveKitSaveable.h"
#include "JournalComponent.generated.h"

class UInteractionComponent;
class UNoteData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FJournalToggledSignature, bool, bOpen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FJournalEntryAddedSignature, const FJournalEntry&, Entry);

/**
 *  The player's journal: every note read (ANoteItem), oldest first. Lives on the player controller
 *  and is saved with it (SaveKit, global "Player" record), so it follows the player between maps.
 *
 *  Open / Close / Toggle Journal (J, Esc closes): shows the mouse cursor, blocks look, movement and
 *  interaction, and fires OnJournalToggled - the HUD shows its journal panel from that
 *  ("Journal Toggled" with the entries). Not paused: the world keeps going while the player reads.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UJournalComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	/** Adds a note asset once. Returns true when it was new */
	UFUNCTION(BlueprintCallable, Category = "Journal")
	bool AddEntry(UNoteData* Note);

	UFUNCTION(BlueprintPure, Category = "Journal")
	bool HasEntry(const UNoteData* Note) const;

	UFUNCTION(BlueprintPure, Category = "Journal")
	const TArray<FJournalEntry>& GetEntries() const { return Entries; }

	/** Opens the journal (not while an item is inspected or interaction is blocked by a scene) */
	UFUNCTION(BlueprintCallable, Category = "Journal")
	void OpenJournal();

	UFUNCTION(BlueprintCallable, Category = "Journal")
	void CloseJournal();

	UFUNCTION(BlueprintCallable, Category = "Journal")
	void ToggleJournal();

	UFUNCTION(BlueprintPure, Category = "Journal")
	bool IsJournalOpen() const { return bOpen; }

	UPROPERTY(BlueprintAssignable, Category = "Journal")
	FJournalToggledSignature OnJournalToggled;

	/** A new note was added (e.g. show "Journal updated") */
	UPROPERTY(BlueprintAssignable, Category = "Journal")
	FJournalEntryAddedSignature OnEntryAdded;

protected:

	/** Read notes, oldest first. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Journal")
	TArray<FJournalEntry> Entries;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

	// ISaveKitSaveable: refreshes every entry's Content from its note asset (edited text shows up in old saves)
	virtual void OnSaveDataLoaded_Implementation() override;

private:

	/** Interaction blocked while open (released on close even if the pawn changed) */
	TWeakObjectPtr<UInteractionComponent> BlockedInteraction;

	bool bOpen = false;
};

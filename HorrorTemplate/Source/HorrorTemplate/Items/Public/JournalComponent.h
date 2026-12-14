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
 *  The same entries are in the phone's Journal app (UHorrorPhoneApp_Journal); new ones show as a badge on its icon.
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

	/** Entries added since the journal (J or the phone's Journal app) was last opened: the app icon's badge */
	UFUNCTION(BlueprintPure, Category = "Journal")
	int32 GetUnseenCount() const { return FMath::Max(Entries.Num() - SeenCount, 0); }

	/** Every entry counts as seen (opening the journal does this) */
	UFUNCTION(BlueprintCallable, Category = "Journal")
	void MarkAllSeen() { SeenCount = Entries.Num(); }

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

	/** How many entries the player has seen (Get Unseen Count). Saved */
	UPROPERTY(SaveGame)
	int32 SeenCount = 0;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

	// ISaveKitSaveable: refreshes every entry's Content from its note asset (edited text shows up in old saves)
	virtual void OnSaveDataLoaded_Implementation() override;

private:

	/** Interaction blocked while open (released on close even if the pawn changed) */
	TWeakObjectPtr<UInteractionComponent> BlockedInteraction;

	bool bOpen = false;
};

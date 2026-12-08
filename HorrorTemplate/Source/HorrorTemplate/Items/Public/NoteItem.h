// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ItemInspectable.h"
#include "NoteTypes.h"
#include "NoteItem.generated.h"

class APlayerController;
class UNoteData;
class USoundBase;

/**
 *  A note, letter, newspaper, photo with writing... Its text is a UNoteData asset (NoteData), so the
 *  same text can sit on several actors and be edited in one place.
 *  Inspected like any view-only item (E), then
 *  E again reads it: the HUD shows its text ("Note Reading Changed"), LMB / RMB turn pages,
 *  E or Esc go back to inspecting, Esc again puts it back. bReadOnInspect skips the inspection.
 *
 *  Every read adds it to the journal (UJournalComponent, once per note) and plays ReadSound.
 *  The first read also grants StoryTagsOnRead, reports Event.Note.Read (context: NoteTag) and
 *  fires "Note Read" with bFirstTime. bHasBeenRead is saved with the level.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API ANoteItem : public AItemInspectable
{
	GENERATED_BODY()

public:

	/** Called by the interaction component when the player starts reading this note */
	void NotifyRead(APlayerController* Reader);

	/** The note asset's content (empty when NoteData isn't set) */
	UFUNCTION(BlueprintPure, Category = "Note")
	const FNoteContent& GetNoteContent() const;

	UFUNCTION(BlueprintPure, Category = "Note")
	UNoteData* GetNoteData() const { return NoteData; }

	UFUNCTION(BlueprintPure, Category = "Note")
	int32 GetPageCount() const { return FMath::Max(GetNoteContent().Pages.Num(), 1); }

	UFUNCTION(BlueprintPure, Category = "Note")
	bool HasBeenRead() const { return bHasBeenRead; }

	UFUNCTION(BlueprintPure, Category = "Note")
	bool ShouldReadOnInspect() const { return bReadOnInspect; }

protected:

	/** What the note says (title, pages, image). Create one: Content Browser → Miscellaneous → Data Asset → Note Data */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note")
	TObjectPtr<UNoteData> NoteData;

	/** Identifies the note to quests (context of Event.Note.Read), e.g. Note.Letter.Mom. Optional */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note")
	FGameplayTag NoteTag;

	/** Story flags granted the first time the note is read */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note")
	FGameplayTagContainer StoryTagsOnRead;

	/** Add the note to the journal when read */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note")
	bool bAddToJournal = true;

	/** E goes straight to reading, without the inspection step */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note")
	bool bReadOnInspect = false;

	/** Paper rustle when reading starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Note")
	TObjectPtr<USoundBase> ReadSound;

	/** True once read. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Note")
	bool bHasBeenRead = false;

	/** The player started reading. bFirstTime: never read before (in this save) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Note", meta = (DisplayName = "Note Read"))
	void BP_OnNoteRead(APlayerController* Reader, bool bFirstTime);
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NoteTypes.generated.h"

class UNoteData;
class UTexture2D;

/**
 *  What a note says: a title and one or more pages. Lives in a UNoteData asset; shown by the HUD while
 *  reading and kept in the journal. Every field is SaveGame, because the journal saves a copy of it
 *  (refreshed from the asset after loading).
 */
USTRUCT(BlueprintType)
struct FNoteContent
{
	GENERATED_BODY()

	/** Shown above the text and as the journal entry name, e.g. "Letter from Mom" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Note")
	FText Title;

	/** The text, one entry per page (LMB / RMB turn pages while reading) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Note", meta = (MultiLine = true))
	TArray<FText> Pages;

	/** Optional picture behind / instead of the text (a scanned handwritten page, a photo). Empty = plain paper */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Note")
	TSoftObjectPtr<UTexture2D> Image;
};

/** One note in the journal */
USTRUCT(BlueprintType)
struct FJournalEntry
{
	GENERATED_BODY()

	/** Identifies the note so it's only added once: the note asset's path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Journal")
	FName Id;

	/** The note asset. Saved as a path; after loading, Content is refreshed from it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Journal")
	TSoftObjectPtr<UNoteData> NoteData;

	/** Copy of the asset's content, ready for the UI */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Journal")
	FNoteContent Content;
};

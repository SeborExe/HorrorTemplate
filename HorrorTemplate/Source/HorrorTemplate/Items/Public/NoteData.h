// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NoteTypes.h"
#include "NoteData.generated.h"

/**
 *  What a note says, as its own asset (Content Browser → Miscellaneous → Data Asset → Note Data).
 *  Note actors (ANoteItem) point at one. The journal keeps a reference to it, so fixing a typo here
 *  also fixes the journal entry in an existing save. Several note actors may share one asset
 *  (copies of the same flyer); the journal lists it once.
 */
UCLASS(BlueprintType)
class HORRORTEMPLATE_API UNoteData : public UDataAsset
{
	GENERATED_BODY()

public:

	/** Title, pages and optional image */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Note", meta = (ShowOnlyInnerProperties))
	FNoteContent Content;
};

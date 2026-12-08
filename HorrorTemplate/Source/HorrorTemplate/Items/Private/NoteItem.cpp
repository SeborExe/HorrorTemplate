// Copyright Epic Games, Inc. All Rights Reserved.

#include "NoteItem.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorGameplayTags.h"
#include "JournalComponent.h"
#include "NoteData.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"

const FNoteContent& ANoteItem::GetNoteContent() const
{
	static const FNoteContent Empty;
	return NoteData ? NoteData->Content : Empty;
}

void ANoteItem::NotifyRead(APlayerController* Reader)
{
	const bool bFirstTime = !bHasBeenRead;
	bHasBeenRead = true;

	if (ReadSound)
	{
		// not a UI sound: it should pause with the game
		UGameplayStatics::PlaySound2D(this, ReadSound, 1.0f, 1.0f, 0.0f, nullptr, this, /*bIsUISound*/ false);
	}

	if (bAddToJournal && Reader)
	{
		if (UJournalComponent* Journal = Reader->FindComponentByClass<UJournalComponent>())
		{
			Journal->AddEntry(NoteData);
		}
	}

	if (bFirstTime)
	{
		if (!StoryTagsOnRead.IsEmpty())
		{
			if (UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this))
			{
				QuestLog->GrantTags(StoryTagsOnRead);
			}
		}

		FQuestEvent Event(HorrorTags::Event_Note_Read);
		if (NoteTag.IsValid())
		{
			Event.ContextTags.AddTag(NoteTag);
		}
		Event.Instigator = Reader;
		UQuestFunctionLibrary::ReportEvent(this, Event);
	}

	BP_OnNoteRead(Reader, bFirstTime);
}

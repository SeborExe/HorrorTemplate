// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneJournalCallApps.h"
#include "HorrorPhoneCallComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhoneWidget.h"
#include "HorrorPhone.h"
#include "JournalComponent.h"
#include "GameFramework/Actor.h"

// ---------------------------------------------------------------- Journal

UHorrorPhoneApp_Journal::UHorrorPhoneApp_Journal()
{
	AppId = TEXT("Journal");
	DisplayName = NSLOCTEXT("HorrorPhone", "JournalApp", "Journal");
	bCloseUp = true;
}

UJournalComponent* UHorrorPhoneApp_Journal::GetJournal() const
{
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	const AActor* OwnerActor = PhoneComponent ? PhoneComponent->GetOwner() : nullptr;
	return OwnerActor ? OwnerActor->FindComponentByClass<UJournalComponent>() : nullptr;
}

UHorrorPhoneWidget* UHorrorPhoneApp_Journal::GetScreen() const
{
	const AHorrorPhone* PhoneActor = GetPhone();
	return PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;
}

void UHorrorPhoneApp_Journal::OnOpened_Implementation()
{
	bOpen = true;
	bInEntry = false;
	EntryIndex = 0;
	PageIndex = 0;

	if (UJournalComponent* Journal = GetJournal())
	{
		BoundJournal = Journal;
		Journal->OnEntryAdded.AddUniqueDynamic(this, &UHorrorPhoneApp_Journal::HandleEntryAdded);
		Journal->MarkAllSeen();
	}

	ShowList();
}

void UHorrorPhoneApp_Journal::OnClosed_Implementation()
{
	bOpen = false;
	bInEntry = false;
	ShownEntries.Reset();

	if (BoundJournal)
	{
		BoundJournal->OnEntryAdded.RemoveDynamic(this, &UHorrorPhoneApp_Journal::HandleEntryAdded);
		BoundJournal = nullptr;
	}
}

int32 UHorrorPhoneApp_Journal::GetBadgeCount_Implementation() const
{
	const UJournalComponent* Journal = GetJournal();
	return Journal ? Journal->GetUnseenCount() : 0;
}

int32 UHorrorPhoneApp_Journal::GetPageCount() const
{
	return ShownEntries.IsValidIndex(EntryIndex) ? FMath::Max(ShownEntries[EntryIndex].Content.Pages.Num(), 1) : 1;
}

void UHorrorPhoneApp_Journal::ShowList()
{
	bInEntry = false;
	ShownEntries.Reset();

	// newest first
	if (const UJournalComponent* Journal = GetJournal())
	{
		const TArray<FJournalEntry>& Entries = Journal->GetEntries();
		for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
		{
			ShownEntries.Add(Entries[Index]);
		}
	}

	EntryIndex = ShownEntries.IsEmpty() ? 0 : FMath::Clamp(EntryIndex, 0, ShownEntries.Num() - 1);

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->JournalShowList(ShownEntries, EntryIndex);
	}
}

void UHorrorPhoneApp_Journal::ShowEntry()
{
	if (!ShownEntries.IsValidIndex(EntryIndex))
	{
		return;
	}

	bInEntry = true;
	PageIndex = FMath::Clamp(PageIndex, 0, GetPageCount() - 1);

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		// opened, or a page turned
		Widget->PlayPageTransition();
		Widget->JournalShowEntry(ShownEntries[EntryIndex], PageIndex, GetPageCount());
	}
}

bool UHorrorPhoneApp_Journal::HandleNavigate_Implementation(FIntPoint Direction)
{
	UHorrorPhoneWidget* Widget = GetScreen();

	if (!bInEntry)
	{
		if (Direction.Y == 0 || ShownEntries.IsEmpty())
		{
			return false;
		}

		const int32 NewIndex = FMath::Clamp(EntryIndex - Direction.Y, 0, ShownEntries.Num() - 1);
		if (NewIndex == EntryIndex)
		{
			return false;
		}

		EntryIndex = NewIndex;
		if (Widget)
		{
			Widget->JournalSelectionChanged(EntryIndex);
		}
		return true;
	}

	// an entry: left / right = page, up / down = scroll
	if (Direction.X != 0)
	{
		const int32 NewPage = FMath::Clamp(PageIndex + Direction.X, 0, GetPageCount() - 1);
		if (NewPage == PageIndex)
		{
			return false;
		}

		PageIndex = NewPage;
		ShowEntry();
		return true;
	}

	if (Direction.Y != 0 && Widget)
	{
		Widget->JournalScroll(Direction.Y);
	}
	return false;
}

bool UHorrorPhoneApp_Journal::HandleSelect_Implementation()
{
	if (!bInEntry)
	{
		if (!ShownEntries.IsValidIndex(EntryIndex))
		{
			return false;
		}

		PageIndex = 0;
		ShowEntry();
		return true;
	}

	// Select in an entry turns to the next page
	if (PageIndex + 1 < GetPageCount())
	{
		++PageIndex;
		ShowEntry();
		return true;
	}

	return false;
}

bool UHorrorPhoneApp_Journal::HandleBack_Implementation()
{
	if (!bInEntry)
	{
		// close the app
		return false;
	}

	// the same entry stays highlighted on the list
	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->PlayPageTransition();
	}
	ShowList();
	return true;
}

void UHorrorPhoneApp_Journal::HandleEntryAdded(const FJournalEntry& NewEntry)
{
	if (!bOpen)
	{
		return;
	}

	if (UJournalComponent* Journal = GetJournal())
	{
		Journal->MarkAllSeen();
	}

	// newest first: everything moves one down
	if (!bInEntry)
	{
		++EntryIndex;
		ShowList();
	}
	else
	{
		// reading: the list is rebuilt when going back; keep pointing at the same entry
		ShownEntries.Insert(NewEntry, 0);
		++EntryIndex;
	}
}

// ---------------------------------------------------------------- Phone

UHorrorPhoneApp_Phone::UHorrorPhoneApp_Phone()
{
	AppId = TEXT("Phone");
	DisplayName = NSLOCTEXT("HorrorPhone", "PhoneApp", "Phone");
	bCloseUp = true;
}

UHorrorPhoneCallComponent* UHorrorPhoneApp_Phone::GetCalls() const
{
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	const AActor* OwnerActor = PhoneComponent ? PhoneComponent->GetOwner() : nullptr;
	return OwnerActor ? OwnerActor->FindComponentByClass<UHorrorPhoneCallComponent>() : nullptr;
}

UHorrorPhoneWidget* UHorrorPhoneApp_Phone::GetScreen() const
{
	const AHorrorPhone* PhoneActor = GetPhone();
	return PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;
}

void UHorrorPhoneApp_Phone::OnOpened_Implementation()
{
	bOpen = true;
	CallIndex = 0;

	if (UHorrorPhoneCallComponent* Calls = GetCalls())
	{
		BoundCalls = Calls;
		Calls->OnCallStateChanged.AddUniqueDynamic(this, &UHorrorPhoneApp_Phone::HandleCallStateChanged);
	}

	Refresh();
}

void UHorrorPhoneApp_Phone::OnClosed_Implementation()
{
	bOpen = false;
	bShowingIncoming = false;
	ShownCalls.Reset();

	if (BoundCalls)
	{
		BoundCalls->OnCallStateChanged.RemoveDynamic(this, &UHorrorPhoneApp_Phone::HandleCallStateChanged);
		BoundCalls = nullptr;
	}
}

int32 UHorrorPhoneApp_Phone::GetBadgeCount_Implementation() const
{
	const UHorrorPhoneCallComponent* Calls = GetCalls();
	return Calls ? Calls->GetNewMissedCount() : 0;
}

void UHorrorPhoneApp_Phone::Refresh()
{
	UHorrorPhoneCallComponent* Calls = GetCalls();
	UHorrorPhoneWidget* Widget = GetScreen();

	if (Calls && Calls->IsRinging())
	{
		bShowingIncoming = true;
		if (Widget)
		{
			Widget->CallShowIncoming(Calls->GetCallerView(), Calls->CanDeclineCall());
		}
		return;
	}

	bShowingIncoming = false;
	ShownCalls = Calls ? Calls->GetRecentCalls() : TArray<FHorrorPhoneCallView>();
	CallIndex = ShownCalls.IsEmpty() ? 0 : FMath::Clamp(CallIndex, 0, ShownCalls.Num() - 1);

	if (Widget)
	{
		Widget->CallShowRecents(ShownCalls, CallIndex);
	}

	// the log is on the screen (the views above still show them as new this time)
	if (Calls)
	{
		Calls->MarkCallsSeen();
	}
}

bool UHorrorPhoneApp_Phone::HandleNavigate_Implementation(FIntPoint Direction)
{
	if (bShowingIncoming || Direction.Y == 0 || ShownCalls.IsEmpty())
	{
		return false;
	}

	const int32 NewIndex = FMath::Clamp(CallIndex - Direction.Y, 0, ShownCalls.Num() - 1);
	if (NewIndex == CallIndex)
	{
		return false;
	}

	CallIndex = NewIndex;
	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->CallSelectionChanged(CallIndex);
	}
	return true;
}

bool UHorrorPhoneApp_Phone::HandleSelect_Implementation()
{
	UHorrorPhoneCallComponent* Calls = GetCalls();
	return bShowingIncoming && Calls && Calls->AnswerCall();
}

bool UHorrorPhoneApp_Phone::HandleBack_Implementation()
{
	if (!bShowingIncoming)
	{
		// close the app
		return false;
	}

	// ringing: decline if allowed; either way the incoming call stays on the screen until it is over
	if (UHorrorPhoneCallComponent* Calls = GetCalls())
	{
		Calls->DeclineCall();
	}
	return true;
}

void UHorrorPhoneApp_Phone::HandleCallStateChanged(EHorrorCallState NewState)
{
	if (bOpen)
	{
		Refresh();
	}
}

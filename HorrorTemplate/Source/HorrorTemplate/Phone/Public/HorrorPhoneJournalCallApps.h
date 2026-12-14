// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorPhoneApp.h"
#include "HorrorPhoneCallTypes.h"
#include "NoteTypes.h"
#include "HorrorPhoneJournalCallApps.generated.h"

class UJournalComponent;
class UHorrorPhoneCallComponent;
class UHorrorPhoneWidget;

/**
 *  Journal app: the same journal as J (UJournalComponent, the player controller's "Journal"), read on the phone.
 *  List (newest first): up / down = entry, Select = open it, Back = home screen.
 *  Entry: left / right = page (Select = next page), up / down = scroll the text, Back = the list.
 *  Its badge = entries not seen yet; opening the app (or J) marks them seen. WBP_Phone draws it from the Journal*
 *  events of UHorrorPhoneWidget.
 */
UCLASS(meta = (DisplayName = "Phone App: Journal"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Journal : public UHorrorPhoneApp
{
	GENERATED_BODY()

public:

	UHorrorPhoneApp_Journal();

	virtual void OnOpened_Implementation() override;
	virtual void OnClosed_Implementation() override;
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) override;
	virtual bool HandleSelect_Implementation() override;
	virtual bool HandleBack_Implementation() override;

	/** Entries not seen yet */
	virtual int32 GetBadgeCount_Implementation() const override;

	/** The player controller's journal */
	UFUNCTION(BlueprintPure, Category="App|Journal")
	UJournalComponent* GetJournal() const;

protected:

	UFUNCTION()
	void HandleEntryAdded(const FJournalEntry& NewEntry);

private:

	/** The entries as last shown, newest first */
	UPROPERTY(Transient)
	TArray<FJournalEntry> ShownEntries;

	UPROPERTY(Transient)
	TObjectPtr<UJournalComponent> BoundJournal;

	int32 EntryIndex = 0;
	int32 PageIndex = 0;
	bool bInEntry = false;
	bool bOpen = false;

	UHorrorPhoneWidget* GetScreen() const;

	void ShowList();
	void ShowEntry();
	int32 GetPageCount() const;
};

/**
 *  Phone app: the incoming call screen while the phone rings (Select = answer, Back = decline when the call allows it,
 *  else Back does nothing), otherwise the call log (newest first, up / down to move, Back = home screen).
 *  Calls live in UHorrorPhoneCallComponent (the player controller's "Calls"); it opens this app when the phone is raised
 *  while ringing. Its badge = missed calls not seen yet (showing the log marks them seen).
 */
UCLASS(meta = (DisplayName = "Phone App: Phone"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Phone : public UHorrorPhoneApp
{
	GENERATED_BODY()

public:

	UHorrorPhoneApp_Phone();

	virtual void OnOpened_Implementation() override;
	virtual void OnClosed_Implementation() override;
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) override;
	virtual bool HandleSelect_Implementation() override;
	virtual bool HandleBack_Implementation() override;

	/** Missed calls not seen yet */
	virtual int32 GetBadgeCount_Implementation() const override;

	/** The player controller's Calls component */
	UFUNCTION(BlueprintPure, Category="App|Phone")
	UHorrorPhoneCallComponent* GetCalls() const;

protected:

	UFUNCTION()
	void HandleCallStateChanged(EHorrorCallState NewState);

private:

	/** The log as last shown, newest first */
	UPROPERTY(Transient)
	TArray<FHorrorPhoneCallView> ShownCalls;

	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneCallComponent> BoundCalls;

	int32 CallIndex = 0;
	bool bShowingIncoming = false;
	bool bOpen = false;

	UHorrorPhoneWidget* GetScreen() const;

	/** The incoming call screen while ringing, else the log */
	void Refresh();
};

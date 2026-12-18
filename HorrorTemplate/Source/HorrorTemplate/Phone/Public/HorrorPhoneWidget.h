// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HorrorPhoneTypes.h"
#include "HorrorPhoneMessageTypes.h"
#include "HorrorPhoneCallTypes.h"
#include "NoteTypes.h"
#include "HorrorUIFade.h"
#include "HorrorPhoneWidget.generated.h"

class UHorrorPhoneApp;
class UHorrorPhoneComponent;
class UTexture2D;

/**
 *  Base class of the phone's screen UI (WBP_Phone), shown by the phone actor's Screen widget component.
 *  Draws only: UHorrorPhoneComponent owns the state and calls the events below whenever something changes
 *  (and all of them once when the phone is first raised). 540 x 960 px, portrait.
 *  Fades: Play Page Transition (called by the phone and its apps on a new page) dips the screen and lets it settle;
 *  Faded Widgets (by name) fade in / out whenever the Blueprint shows / hides them.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorPhoneWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UHorrorPhoneWidget(const FObjectInitializer& ObjectInitializer);

	/** A new page is on the screen: it starts dim and settles (UI Fades -> Phone Page Fade Time / Start Opacity) */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void PlayPageTransition();

	/** Set by the phone component when it first finds the widget */
	void SetPhoneComponent(UHorrorPhoneComponent* InPhoneComponent);

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneComponent* GetPhoneComponent() const;

	/** Rebuild the home screen: the visible apps in order (grid, Columns per row) and the highlighted one */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ShowHome(const TArray<UHorrorPhoneApp*>& Apps, int32 SelectedIndex, int32 Columns);

	/** The highlighted app on the home screen changed (index into the ShowHome list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void SelectionChanged(int32 SelectedIndex);

	/** An app was opened: show its page */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void AppOpened(UHorrorPhoneApp* App);

	/** The open app was closed: show the home screen again */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void AppClosed(UHorrorPhoneApp* App);

	/** The LED (flashlight) went on / off */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void FlashlightChanged(bool bOn);

	/** Battery percentage (0-100, whole numbers) or the low battery state changed */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void BatteryChanged(float Percent, bool bLow);

	/** The clock text changed (the running clock's minute, Set / Advance Phone Time, Set Clock Text) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ClockChanged(const FText& Time);

	/**
	 *  The battery ran out (or the phone was raised while dead): show / hide BatteryEmptyPanel (black, an empty battery
	 *  icon). The phone hides the whole screen Dead Screen Time after bShow, so the panel is only seen that long
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Battery")
	void ShowBatteryEmpty(bool bShow);

	/** The battery fell below a warning level: show LowBatteryPopup ("Battery low", Percent %) / hide it again */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Battery")
	void ShowLowBatteryWarning(bool bShow, int32 Percent);

	/** Stowed / Using / Torch, e.g. dim the screen while the phone is held as a flashlight */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void ModeChanged(EHorrorPhoneMode Mode);

	/** An app's badge may have changed (Get Badge Count on the apps), e.g. a new unread message */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone")
	void BadgesChanged();

	/** A message came while the phone UI is up but its chat is not open: a banner over the screen */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessageNotification(const FHorrorPhoneContactView& Contact, const FText& Text);

	// ---------- Messages app (UHorrorPhoneApp_Messages)

	/** Show the contacts list (most recent chat first) with the highlighted contact */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesShowContacts(const TArray<FHorrorPhoneContactView>& Contacts, int32 SelectedIndex);

	/** The highlighted contact changed (index into the Messages Show Contacts list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesContactSelected(int32 SelectedIndex);

	/** Show the chat with the contact: all its messages, oldest first (scroll to the end) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesShowChat(const FHorrorPhoneContactView& Contact, const TArray<FHorrorPhoneMessage>& Messages);

	/** A new message in the open chat (add a bubble at the end, scroll to it) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesMessageAdded(const FHorrorPhoneMessage& Message);

	/**
	 *  The open chat's state: the contact "typing...", the replies under the chat (SelectedReply = highlighted,
	 *  -1 = no replies) and the text in the input field (the chosen reply being typed)
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesStatusChanged(bool bContactTyping, const TArray<FHorrorPhoneReplyView>& Replies, int32 SelectedReply, const FText& TypedText);

	/** Up / down in a chat with no replies: scroll the messages (Direction +1 = up / older) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Messages")
	void MessagesScroll(int32 Direction);

	// ---------- Gallery app (UHorrorPhoneApp_Gallery)

	/** Show the photo grid, newest first (Columns per row), with the highlighted one. Empty = "No photos" */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Gallery")
	void GalleryShowGrid(const TArray<UTexture2D*>& Photos, int32 SelectedIndex, int32 Columns);

	/** The highlighted thumbnail changed (index into the Gallery Show Grid list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Gallery")
	void GallerySelectionChanged(int32 SelectedIndex);

	/** Show one photo big: its time, and "Index + 1 / Count" */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Gallery")
	void GalleryShowPhoto(UTexture2D* Photo, const FText& Time, int32 Index, int32 Count);

	/** Show / hide "Delete photo?  LMB / E: Delete   RMB: Cancel" over the photo */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Gallery")
	void GalleryDeletePrompt(bool bShow);

	// ---------- Journal app (UHorrorPhoneApp_Journal)

	/** Show the journal's entries, newest first, with the highlighted one. Empty = "No entries yet" */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Journal")
	void JournalShowList(const TArray<FJournalEntry>& Entries, int32 SelectedIndex);

	/** The highlighted entry changed (index into the Journal Show List list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Journal")
	void JournalSelectionChanged(int32 SelectedIndex);

	/** Show one entry: its title, page Page (0 based) of PageCount, its image if any (scroll to the top) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Journal")
	void JournalShowEntry(const FJournalEntry& Entry, int32 Page, int32 PageCount);

	/** Up / down in an entry: scroll its text (Direction +1 = up) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Journal")
	void JournalScroll(int32 Direction);

	// ---------- Phone app (UHorrorPhoneApp_Phone, UHorrorPhoneCallComponent)

	/** The phone rings: the incoming call screen (name, picture, "LMB / E: Answer", "RMB: Decline" when bCanDecline) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Call")
	void CallShowIncoming(const FHorrorPhoneCallView& Caller, bool bCanDecline);

	/** The call log, newest first, with the highlighted one. Empty = "No recent calls" */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Call")
	void CallShowRecents(const TArray<FHorrorPhoneCallView>& Calls, int32 SelectedIndex);

	/** The highlighted call changed (index into the Call Show Recents list) */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Call")
	void CallSelectionChanged(int32 SelectedIndex);

	/** bInCall: the "in call" screen (Caller's name, a timer from Get Call Seconds), the phone is at the ear. False: it ended */
	UFUNCTION(BlueprintImplementableEvent, Category="Phone|Call")
	void CallScreen(bool bInCall, const FHorrorPhoneCallView& Caller);

protected:

	/** Children that fade in / out when the Blueprint shows / hides them. Times below 0 = UI Fades in Project Settings */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Fades")
	TArray<FHorrorFadedWidget> FadedWidgets;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	TWeakObjectPtr<UHorrorPhoneComponent> PhoneComponent;

	/** The whole screen's page transition */
	FHorrorUIFader PageFader;

	/** Fades of the Faded Widgets */
	FHorrorUIFadeWatch FadeWatch;
};

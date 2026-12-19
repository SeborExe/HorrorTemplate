// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "ItemTypes.h"
#include "NoteTypes.h"
#include "QuestSystemTypes.h"
#include "HorrorSettings.h"
#include "HorrorUIFade.h"
#include "HorrorHUDWidget.generated.h"

class AItemBase;
class ANoteItem;
class UJournalComponent;
class UHidingComponent;
class UInventoryComponent;
class UInteractionComponent;
class UQuestManagerComponent;

/** What the phone banner slot of the HUD shows (UHorrorHUDWidget's phone banner queue) */
enum class EHorrorHUDPhoneBanner : uint8
{
	None,
	Message,
	IncomingCall,
	MissedCall
};

/** One phone banner, shown or waiting */
struct FHorrorHUDPhoneBanner
{
	EHorrorHUDPhoneBanner Kind = EHorrorHUDPhoneBanner::None;
	FText Title;
	FText Text;
};

/**
 *  Base HUD widget for the horror game. Spawned by AHorrorMainPlayerController.
 *  Listens to the inventory (on the controller) and the interaction component (on
 *  the possessed pawn) and forwards everything to Blueprint events, so the layout
 *  lives entirely in a WBP_ subclass:
 *   - Interaction Prompt Changed  - show / hide "E: Flashlight", "E: Open", "Locked"
 *   - Inspection Changed          - enter / leave item inspection ("E: Take", "Esc: Put back")
 *   - Inventory Changed           - rebuild an item list
 *   - Equipped Changed            - update hand slot icons
 *   - Quests Changed              - rebuild the task list from the quest log
 *   - Show / Hide Scene Text      - a line over the screen during scenes ("3:00 AM"), drawn above fades
 *   - Control Hint Changed        - a small line of keys at the bottom (fuse box minigame)
 *   - Subtitle / Hide Subtitle    - the player character's monologue lines (UMonologueComponent)
 *   - Note Reading Changed        - show / hide a note's text while reading, page turns
 *   - Journal Toggled             - open / close the journal panel with all read notes
 *   - Journal Entry Added         - a new note went into the journal ("Journal updated")
 *   - Hidden Changed / Breath Changed - in a hiding spot: hints ("E Leave", "LMB Peek", "Space Hold breath"), breath bar
 *   - Game Over                   - the death screen text (UHorrorGameFlowLibrary::GameOver), drawn above the fade
 *   - Chapter End                 - the end-of-chapter screen (UHorrorGameFlowLibrary::EndChapter), drawn above the fade
 *   - Settings Changed            - the player's options changed (e.g. subtitle size); also once at the start
 *   - Phone Notification          - a text message came while the phone is away ("New message from Mom")
 *   - Hide Phone Notification     - its time is up (or a call needs the slot)
 *   - Phone Call                  - "Incoming call" / "Missed call" banner, or hide it
 *  Phone banners go through one queue here: one at a time, never on top of each other.
 *  Faded Widgets: children (by name) that fade in / out by themselves whenever the Blueprint shows / hides them,
 *  so the graphs only set visibility (UI Fades in Project Settings -> Horror Template).
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	/** Inventory being displayed */
	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> Inventory;

	/** Interaction component of the currently possessed pawn */
	UPROPERTY(Transient)
	TObjectPtr<UInteractionComponent> Interaction;

	/** Quest log being displayed (lives on the controller) */
	UPROPERTY(Transient)
	TObjectPtr<UQuestManagerComponent> QuestManager;

	/** Journal being displayed (lives on the controller) */
	UPROPERTY(Transient)
	TObjectPtr<UJournalComponent> Journal;

	/** Hiding component of the possessed pawn */
	UPROPERTY(Transient)
	TObjectPtr<UHidingComponent> Hiding;

	/** How long a message banner stays up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Phone", meta = (ClampMin = 0.5, Units = "s"))
	float PhoneBannerTime = 4.0f;

	/** How long a "Missed call" banner stays up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Phone", meta = (ClampMin = 0.5, Units = "s"))
	float MissedCallBannerTime = 4.0f;

	/** A short empty moment between two banners, so the next one reads as new */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Phone", meta = (ClampMin = 0, Units = "s"))
	float PhoneBannerGap = 0.35f;

	/** Banners waiting at most; the oldest is dropped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Phone", meta = (ClampMin = 1))
	int32 MaxQueuedPhoneBanners = 4;

	/**
	 *  Children that fade in when shown and fade out when hidden (Collapsed / Hidden), found by name when the HUD is
	 *  built; missing names are skipped (listed once in the log). Times below 0 = UI Fades in Project Settings
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD|Fades")
	TArray<FHorrorFadedWidget> FadedWidgets;

public:

	UHorrorHUDWidget(const FObjectInitializer& ObjectInitializer);

	/** Binds to an inventory and pushes its current state to Blueprint. Call once after creation */
	void SetupInventory(UInventoryComponent* InInventory);

	/** Binds to a pawn's interaction component, unbinding the previous one. Call on every possess (null on unpossess) */
	void SetupInteraction(UInteractionComponent* InInteraction);

	/** Binds to a quest log and pushes its active quests to Blueprint. Call once after creation */
	void SetupQuests(UQuestManagerComponent* InQuestManager);

	/** Binds to the journal. Call once after creation */
	void SetupJournal(UJournalComponent* InJournal);

	/** Binds to a pawn's hiding component (null on unpossess). Call on every possess */
	void SetupHiding(UHidingComponent* InHiding);

	/** Returns the journal (for the journal panel), or null */
	UFUNCTION(BlueprintPure, Category="HUD")
	UJournalComponent* GetJournal() const { return Journal; }

	/** Shows a line of scene text (USceneControlComponent, Time Skip) */
	void ShowSceneText(const FText& Text);

	/** Hides the scene text */
	void HideSceneText();

	/** Shows a small control hint at the bottom (e.g. the fuse box minigame keys) */
	void ShowControlHint(const FText& HintText);

	/** Hides the control hint */
	void HideControlHint();

	/** Shows a monologue line (UMonologueComponent). Speaker empty = the player character */
	void ShowSubtitle(const FText& Speaker, const FText& Text, float Duration);

	/** Hides the monologue line */
	void HideSubtitle();

	/** Shows the game over screen (UHorrorGameFlowSubsystem) */
	void ShowGameOver(const FText& Message);

	/** Shows the end-of-chapter screen (UHorrorGameFlowSubsystem::EndChapter) */
	void ShowChapterEnd(const FText& ChapterTitle, const FText& ChapterSubtitle);

	/** The player's options (UHorrorSettingsSubsystem): at the start and after every change */
	void ApplySettings(const FHorrorSettingsData& Settings) { BP_SettingsChanged(Settings); }

	/**
	 *  A phone message came while the phone is away (UHorrorMessagesComponent): "New message from Title" for
	 *  Phone Banner Time, after the banners before it. A newer message from the same Title only replaces the text of
	 *  the shown / waiting one
	 */
	void QueuePhoneMessage(const FText& Title, const FText& Text);

	/** The phone rings (UHorrorPhoneCallComponent): Caller + Status at once, kept until Hide Incoming Call. A banner it pushes away waits for its turn again */
	void ShowIncomingCall(const FText& Caller, const FText& Status);

	/** The call stopped ringing (answered, declined, missed, the phone was taken out) */
	void HideIncomingCall();

	/** "Missed call" from Caller, queued like a message (Missed Call Banner Time) */
	void QueueMissedCall(const FText& Caller, const FText& Status);

protected:

	/** Finds the Faded Widgets */
	virtual void NativeConstruct() override;

	/** Unbinds from everything */
	virtual void NativeDestruct() override;

	/** Fades the Faded Widgets the Blueprint showed / hid on its own (timers, clicks) */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Works out the current prompt from the interaction component and sends it to Blueprint */
	void RefreshPrompt();

	UFUNCTION()
	void HandleFocusedItemChanged(AItemBase* Item);

	UFUNCTION()
	void HandleFocusedInteractableChanged(AActor* Interactable);

	UFUNCTION()
	void HandleInspectStateChanged(bool bInspecting);

	UFUNCTION()
	void HandleInventoryChanged();

	UFUNCTION()
	void HandleEquippedChanged(EItemEquipHand Hand, AItemBase* Item);

	UFUNCTION()
	void HandleQuestDataChanged();

	UFUNCTION()
	void HandleReadingChanged(bool bReading, ANoteItem* Note, int32 Page);

	UFUNCTION()
	void HandleJournalToggled(bool bOpen);

	UFUNCTION()
	void HandleJournalEntryAdded(const FJournalEntry& Entry);

	UFUNCTION()
	void HandleHiddenChanged(bool bHidden);

	UFUNCTION()
	void HandleBreathChanged(float Breath, bool bHoldingBreath);

	/**
	 *  Show or hide the interaction prompt. Text is the item's display name when
	 *  bIsItem is true, otherwise the interactable's GetInteractionText (e.g. "Open").
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Interaction Prompt Changed"))
	void BP_InteractionPromptChanged(bool bVisible, const FText& Text, bool bIsItem);

	/** Inspection started (Item set) or ended (Item null). bCanPickUp tells whether "Take" should be offered */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Inspection Changed"))
	void BP_InspectionChanged(bool bInspecting, AItemBase* Item, bool bCanPickUp);

	/** The held item list changed */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Inventory Changed"))
	void BP_InventoryChanged(const TArray<AItemBase*>& Items);

	/** A hand slot changed. Item is null when the hand was emptied */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Equipped Changed"))
	void BP_EquippedChanged(EItemEquipHand Hand, AItemBase* Item);

	/**
	 *  Something in the quest log changed (fired once per change, not per objective).
	 *  ActiveQuests holds title, current step and objectives with "x / N" progress -
	 *  Get Objective Progress Text turns an objective into "3 / 5"
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Quests Changed"))
	void BP_QuestsChanged(const TArray<FQuestView>& ActiveQuests);

	/** Show a line of text over the screen (time skip "3:00 AM", chapter title). Fades / animations are up to the widget */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Show Scene Text"))
	void BP_ShowSceneText(const FText& Text);

	/** Hide the scene text */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Hide Scene Text"))
	void BP_HideSceneText();

	/** Show (bShowHint) or hide a small line of control keys at the bottom of the screen, e.g. "[LMB] Flip switch" */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Control Hint Changed"))
	void BP_ControlHintChanged(bool bShowHint, const FText& HintText);

	/**
	 *  A monologue line: show Text at the bottom (Speaker: a name in front, empty = the player character).
	 *  Duration = how long it stays (Hide Subtitle comes by itself), e.g. for a typewriter / fade
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Subtitle"))
	void BP_ShowSubtitle(const FText& Speaker, const FText& Text, float Duration);

	/** The monologue line ended */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Hide Subtitle"))
	void BP_HideSubtitle();

	/** The player died (caught). Show Message over the black screen; the game reloads the last save by itself */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Game Over"))
	void BP_ShowGameOver(const FText& Message);

	/**
	 *  The chapter ended: show ChapterTitle ("End of Chapter One") and ChapterSubtitle over the black screen, e.g. in a
	 *  ChapterEndPanel (fades in by itself). The main menu opens by itself after the end screen's time
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Chapter End"))
	void BP_ShowChapterEnd(const FText& ChapterTitle, const FText& ChapterSubtitle);

	/** The player's options: e.g. Subtitle Scale for the subtitle font size. Comes at the start and after every change */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Settings Changed"))
	void BP_SettingsChanged(const FHorrorSettingsData& Settings);

	/**
	 *  Reading a note started, stopped or turned a page. Show Content.Title and Content.Pages[Page]
	 *  (and Content.Image if set) over the screen; hide it when bReading is false.
	 *  PageCount > 1 = show "LMB / RMB" page hints and "Page x / y"
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Note", meta = (DisplayName = "Note Reading Changed"))
	void BP_NoteReadingChanged(bool bReading, const FNoteContent& Content, int32 Page, int32 PageCount);

	/** The journal opened (Entries = every read note, oldest first) or closed. The mouse cursor is shown while open */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Journal", meta = (DisplayName = "Journal Toggled"))
	void BP_JournalToggled(bool bOpen, const TArray<FJournalEntry>& Entries);

	/** A note was added to the journal for the first time */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Journal", meta = (DisplayName = "Journal Entry Added"))
	void BP_JournalEntryAdded(const FJournalEntry& Entry);

	/** The player got into (true) or out of a hiding spot. Show / hide the hiding hints */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Hiding", meta = (DisplayName = "Hidden Changed"))
	void BP_HiddenChanged(bool bHidden);

	/** Breath 0..1 changed (holding it in a hiding spot, or refilling). Show a bar while below 1 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Hiding", meta = (DisplayName = "Breath Changed"))
	void BP_BreathChanged(float Breath, bool bHoldingBreath);

	/**
	 *  A phone message came while the phone is put away: show the banner, e.g. "New message from <Title>" with Text
	 *  under it. Sent again with a new Text for the same sender. Hide Phone Notification hides it (no own timer)
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Phone", meta = (DisplayName = "Phone Notification"))
	void BP_PhoneNotification(const FText& Title, const FText& Text);

	/** Hide the message banner now (its time is up, or a call takes the place). The C++ queue decides how long it stays */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Phone", meta = (DisplayName = "Hide Phone Notification"))
	void BP_HidePhoneNotification();

	/**
	 *  Phone call banner. bShow: show Caller with Status under it ("Incoming call" / "Missed call"). bShow false: hide
	 *  it now. The C++ queue decides how long it stays (no own timer)
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD|Phone", meta = (DisplayName = "Phone Call"))
	void BP_PhoneCall(const FText& Caller, const FText& Status, bool bShow);

private:

	/** Fades of the Faded Widgets */
	FHorrorUIFadeWatch FadeWatch;

	/** The phone banner on screen (Kind None = nothing) and the ones waiting, oldest first */
	FHorrorHUDPhoneBanner ShownPhoneBanner;
	TArray<FHorrorHUDPhoneBanner> PhoneBannerQueue;

	/** Time of the shown banner, or the gap before the next one */
	FTimerHandle PhoneBannerQueueTimer;
	bool bPhoneBannerGap = false;

	void EnqueuePhoneBanner(const FHorrorHUDPhoneBanner& Banner);
	void ShowPhoneBanner(const FHorrorHUDPhoneBanner& Banner);
	void HideShownPhoneBanner();

	/** After a banner went away: the next one after the gap */
	void ContinuePhoneBanners();
	void ShowNextPhoneBanner();
	void HandlePhoneBannerTimer();
	void SetPhoneBannerTimer(float Seconds);
	void ClearPhoneBannerTimer();
};

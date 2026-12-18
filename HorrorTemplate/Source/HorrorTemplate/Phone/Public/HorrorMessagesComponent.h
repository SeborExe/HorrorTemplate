// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SaveKitSaveable.h"
#include "HorrorPhoneMessageTypes.h"
#include "HorrorQuestManagerComponent.h"
#include "HorrorMessagesComponent.generated.h"

class UDialogueAsset;
class USoundBase;
struct FDialogueNode;
struct FDialogueSystemContext;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHorrorPhoneMessageAddedSignature, UHorrorPhoneContact*, Contact, const FHorrorPhoneMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorPhoneChatChangedSignature, UHorrorPhoneContact*, Contact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHorrorPhoneConversationFinishedSignature, UHorrorPhoneContact*, Contact, UDialogueAsset*, Conversation);

/** "When this happens in this quest, this contact starts this phone conversation" */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneQuestConversation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Conversation", meta = (Categories = "Quest"))
	FGameplayTag QuestTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Conversation")
	EQuestMonologueMoment Moment = EQuestMonologueMoment::StepEntered;

	/** For Step Entered: the step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Conversation", meta = (EditCondition = "Moment == EQuestMonologueMoment::StepEntered"))
	FGameplayTag StepTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Conversation")
	TObjectPtr<UHorrorPhoneContact> Contact;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Conversation")
	TObjectPtr<UDialogueAsset> Conversation;
};

/**
 *  The phone's text messages: contacts, chats and conversations written as dialogue graphs. Lives on the player
 *  controller ("Messages") and is saved with it (SaveKit, "Player" record): history, unread counts and the running
 *  conversations (also in the middle; after a load the current message is typed again / the replies come back).
 *
 *  A conversation is a UDialogueAsset (DLG_SMS_*), read like this:
 *   - a node's Text is a message from the contact; Speaker Name = Player Speaker Name ("Me") makes it the player's
 *     own message (typed and sent by itself). Empty Text = no message (a pure branch / a Choice with only answers);
 *   - the contact's messages come after Reply Delay plus "typing..." (length / Contact Typing Speed);
 *   - Flow Choice: its options are the replies under the chat. The chosen text is typed into the input field and
 *     sent; then the option's actions run (story tags, quests...) and its next node follows. An option written as
 *     "[...]" (e.g. "[Don't answer]") sends nothing;
 *   - conditions (tags) on nodes and options work as in spoken dialogues; Choice Time Limit is not used here.
 *  Conversations run in the background: with the chat not open a message counts as unread, plays the notification
 *  sound and shows "New message" (the HUD, or the phone screen while it is in the hand). Replies wait for the player.
 *  Start: Start Phone Conversation (Blueprint), an AHorrorEventTrigger, the dialogue action "Start Phone Conversation"
 *  or QuestConversations here. Quest events: Event.Phone.MessageReceived / Event.Phone.ConversationFinished with the
 *  contact's ContactTag.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorMessagesComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UHorrorMessagesComponent();

	/** The first local player's Messages (on its controller), or null */
	static UHorrorMessagesComponent* Get(const UObject* WorldContextObject);

	/** Starts a conversation of the first local player (see Start Phone Conversation) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages", meta = (WorldContext = "WorldContextObject", DisplayName = "Start Phone Conversation For Player"))
	static bool StartPhoneConversationForPlayer(const UObject* WorldContextObject, UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, bool bReplaceRunning = true);

	/**
	 *  The contact starts writing (the contact shows up on the list if it wasn't there).
	 *  bReplaceRunning: a conversation already running with this contact is dropped; false = refuse.
	 *  False when the contact / conversation is empty, it has no start node available, or one runs and may not be replaced
	 */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	bool StartPhoneConversation(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, bool bReplaceRunning = true);

	/** Drops the contact's running conversation (no Conversation Finished) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	void StopPhoneConversation(UHorrorPhoneContact* Contact);

	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	bool IsConversationRunning(const UHorrorPhoneContact* Contact) const;

	/** Puts the contact on the list (with its History) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	void RevealContact(UHorrorPhoneContact* Contact);

	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	bool IsContactRevealed(const UHorrorPhoneContact* Contact) const;

	/** Adds a message at once, without a conversation (e.g. something that happened off-screen). bNotify: unread + sound + notification for a contact's message */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	void AddMessage(UHorrorPhoneContact* Contact, EHorrorMessageSender Sender, FText Text, bool bNotify = true);

	/** Revealed contacts, most recent chat first */
	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	TArray<FHorrorPhoneContactView> GetContactViews() const;

	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	bool GetContactView(const UHorrorPhoneContact* Contact, FHorrorPhoneContactView& OutView) const;

	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	TArray<FHorrorPhoneMessage> GetChatMessages(const UHorrorPhoneContact* Contact) const;

	/** The replies the player can send now (empty = none) */
	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	TArray<FHorrorPhoneReplyView> GetReplies(const UHorrorPhoneContact* Contact) const;

	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	bool IsContactTyping(const UHorrorPhoneContact* Contact) const;

	/** What is in the input field now (the player's message being typed) */
	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	FText GetTypedText(const UHorrorPhoneContact* Contact) const;

	/** Sends the reply OptionIndex (from Get Replies). False when it can't be sent now */
	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	bool ChooseReply(UHorrorPhoneContact* Contact, int32 OptionIndex);

	UFUNCTION(BlueprintCallable, Category = "Phone|Messages")
	void MarkRead(UHorrorPhoneContact* Contact);

	/** Unread messages of all contacts (the app icon's badge) */
	UFUNCTION(BlueprintPure, Category = "Phone|Messages")
	int32 GetUnreadCount() const;

	/** The chat on the screen now, null = none (set by the Messages app) */
	void SetViewedContact(UHorrorPhoneContact* Contact);

	/** A message was added to a chat (also the player's) */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Messages")
	FHorrorPhoneMessageAddedSignature OnMessageAdded;

	/** Typing, replies, the input field, unread or the contacts list changed */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Messages")
	FHorrorPhoneChatChangedSignature OnChatChanged;

	/** A conversation reached its end */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Messages")
	FHorrorPhoneConversationFinishedSignature OnConversationFinished;

	// ISaveKitSaveable: running conversations continue from the saved node
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** Contacts this player can have. Known From Start ones are on the list at once; others come with a message */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages")
	TArray<TObjectPtr<UHorrorPhoneContact>> Contacts;

	/** Conversations started by quest moments (started / step entered / completed / failed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages")
	TArray<FHorrorPhoneQuestConversation> QuestConversations;

	/** A dialogue node with this Speaker Name is the player's own message (not case sensitive) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages")
	FText PlayerSpeakerName;

	/** Seconds before the contact starts typing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float ReplyDelay = 1.5f;

	/** Letters per second of the contact's "typing..." */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 1))
	float ContactTypingSpeed = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float MinTypingTime = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float MaxTypingTime = 7.0f;

	/** Chance that the contact's "typing..." stops before the message and starts again after a pause (hesitation) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, ClampMax = 1))
	float TypingPauseChance = 0.3f;

	/** The most such pauses before one message */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, ClampMax = 5))
	int32 MaxTypingPauses = 1;

	/** Seconds of silence in a typing pause (random between Min and Max) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float TypingPauseMin = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float TypingPauseMax = 4.0f;

	/** Letters per second the player's message goes into the input field */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 1))
	float PlayerTypingSpeed = 24.0f;

	/** Seconds between the typed text and the sent message */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Timing", meta = (ClampMin = 0, Units = "s"))
	float SendPause = 0.35f;

	/** A message came while its chat was not open (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Sounds")
	TObjectPtr<USoundBase> NotificationSound;

	/** A message came into the open chat (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Sounds")
	TObjectPtr<USoundBase> ReceivedSound;

	/** The player's message was sent (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages|Sounds")
	TObjectPtr<USoundBase> SentSound;

	/** Show "New message from X" on the HUD while the phone is away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Messages")
	bool bShowHUDNotification = true;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** Every revealed contact's chat. Saved */
	UPROPERTY(SaveGame)
	TArray<FHorrorPhoneThread> Threads;

	/** Grows with every message (LastActivity). Saved */
	UPROPERTY(SaveGame)
	int32 ActivityCounter = 0;

	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneContact> ViewedContact;

	TWeakObjectPtr<UHorrorQuestManagerComponent> BoundQuestLog;

	int32 FindThread(const UHorrorPhoneContact* Contact) const;

	/** The contact's chat, created (with History) when missing */
	int32 EnsureThread(UHorrorPhoneContact* Contact);

	UHorrorPhoneContact* GetThreadContact(int32 Index) const;
	UDialogueAsset* GetThreadDialogue(int32 Index) const;
	const FDialogueNode* GetThreadNode(int32 Index) const;

	FDialogueSystemContext MakeContext() const;
	bool IsPlayerNode(const FDialogueNode& Node) const;

	/** Conversation flow (indices stay valid: chats are only ever added) */
	void EnterNode(int32 Index, FName NodeId);
	void DeliverNode(int32 Index);
	void AfterDelivered(int32 Index);
	void SendPending(int32 Index);
	void FinishConversation(int32 Index, bool bReachedEnd);

	/** After a load: continue the saved conversation */
	void ResumeThread(int32 Index);

	/** Adds a message: unread, sounds, notification, quest event, OnMessageAdded */
	void PushMessage(int32 Index, EHorrorMessageSender Sender, const FText& Text, bool bNotify);

	/** The player is reading this chat now (phone UI open in it) */
	bool IsViewing(int32 Index) const;

	void ShowNotification(int32 Index, const FText& Text) const;
	void NotifyChatChanged(int32 Index);
	void RefreshPhoneBadges() const;
	void ReportPhoneEvent(const FGameplayTag& EventTag, int32 Index) const;
	void PlayMessageSound(USoundBase* Sound) const;
	FText GetClockText() const;

	void HandleQuestMoment(EQuestMonologueMoment Moment, const FGameplayTag& QuestTag, const FGameplayTag& StepTag);

	/** "[...]" or empty: a choice that sends nothing */
	static bool IsSilentReply(const FText& Text);
};

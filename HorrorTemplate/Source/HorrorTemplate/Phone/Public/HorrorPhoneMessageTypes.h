// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "HorrorPhoneMessageTypes.generated.h"

class UTexture2D;
class UDialogueAsset;
class USoundBase;

/** Who wrote a phone message */
UENUM(BlueprintType)
enum class EHorrorMessageSender : uint8
{
	/** The contact (left bubble) */
	Contact,
	/** The player (right bubble) */
	Player
};

/** One message in a chat */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneMessage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Message")
	EHorrorMessageSender Sender = EHorrorMessageSender::Contact;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Message", meta = (MultiLine = true))
	FText Text;

	/** Shown under the bubble, e.g. 23:41. Empty = no time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Message")
	FText Time;
};

/**
 *  A person in the phone's Messages app (Data Asset, DA_Contact_*). Conversations with them are dialogue graphs
 *  (UDialogueAsset, DLG_SMS_*) started by UHorrorMessagesComponent. The same contact can call the player
 *  (UHorrorPhoneCallComponent, a spoken dialogue DLG_Call_*): its name is the speaker's, Call Babble its voice.
 */
UCLASS(BlueprintType)
class HORRORTEMPLATE_API UHorrorPhoneContact : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Name on the contacts list and over the chat, e.g. Mom */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact")
	FText DisplayName;

	/** Picture next to the name. Empty = the widget draws the first letter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact")
	TSoftObjectPtr<UTexture2D> Avatar;

	/** Context tag of the contact's quest events (Event.Phone.MessageReceived / ConversationFinished), e.g. Contact.Mom */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact")
	FGameplayTag ContactTag;

	/** On the contacts list from the start (when listed in the Messages component's Contacts). Else it shows up with its first message or Reveal Contact */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact")
	bool bKnownFromStart = false;

	/** Older messages already in the chat when the contact shows up (oldest first) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact", meta = (TitleProperty = "Text"))
	TArray<FHorrorPhoneMessage> History;

	/** Phone calls: short "babble" played every few letters of the contact's lines that have no recorded voice. Empty = silence */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact|Call")
	TObjectPtr<USoundBase> CallBabbleSound;

	/** Phone calls: random pitch of the babble (min, max), lower = deeper voice */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact|Call")
	FVector2D CallBabblePitchRange = FVector2D(0.9, 1.1);
};

/** What the Messages app shows for one contact */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneContactView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Messages")
	TObjectPtr<UHorrorPhoneContact> Contact = nullptr;

	UPROPERTY(BlueprintReadOnly, Category="Messages")
	FText DisplayName;

	/** Null = no picture */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	TObjectPtr<UTexture2D> Avatar = nullptr;

	/** The newest message (empty chat = empty) */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	FText LastMessage;

	UPROPERTY(BlueprintReadOnly, Category="Messages")
	FText LastTime;

	/** The newest message is the player's */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	bool bLastFromPlayer = false;

	UPROPERTY(BlueprintReadOnly, Category="Messages")
	int32 UnreadCount = 0;

	/** The contact is "typing..." */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	bool bTyping = false;
};

/** One answer the player can send (an option of the dialogue's Choice node) */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneReplyView
{
	GENERATED_BODY()

	/** Index into the node's options (for Choose Reply) */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	int32 OptionIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category="Messages")
	FText Text;

	/** Shown but can't be sent (its conditions are not met, Show When Locked) */
	UPROPERTY(BlueprintReadOnly, Category="Messages")
	bool bLocked = false;
};

/** What a chat is doing right now (not saved: rebuilt from the saved node after a load) */
enum class EHorrorPhoneChatPhase : uint8
{
	Idle,
	/** Before the contact starts typing */
	Waiting,
	/** The contact is "typing..." */
	ContactTyping,
	/** The replies are shown */
	WaitingReply,
	/** The player's text goes into the input field letter by letter */
	PlayerTyping,
	/** Typed, about to be sent */
	Sending
};

/** One chat: the saved history and conversation progress, plus the running state */
USTRUCT()
struct HORRORTEMPLATE_API FHorrorPhoneThread
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TSoftObjectPtr<UHorrorPhoneContact> Contact;

	UPROPERTY(SaveGame)
	TArray<FHorrorPhoneMessage> Messages;

	UPROPERTY(SaveGame)
	int32 UnreadCount = 0;

	/** Order on the contacts list: higher = more recent */
	UPROPERTY(SaveGame)
	int32 LastActivity = 0;

	/** The running conversation (none = no conversation) and its current node */
	UPROPERTY(SaveGame)
	TSoftObjectPtr<UDialogueAsset> Dialogue;

	UPROPERTY(SaveGame)
	FName NodeId;

	/** The current node's message is already in Messages */
	UPROPERTY(SaveGame)
	bool bNodeDelivered = false;

	// ---------- running state (not saved)

	EHorrorPhoneChatPhase Phase = EHorrorPhoneChatPhase::Idle;

	/** Seconds left in Waiting / ContactTyping / Sending */
	float Timer = 0.0f;

	/** Shown while WaitingReply */
	TArray<FHorrorPhoneReplyView> Replies;

	/** The chosen option (INDEX_NONE = the player's own line of a node) and its text, typed so far */
	int32 PendingOption = INDEX_NONE;
	FText PendingText;
	float TypedProgress = 0.0f;
	int32 TypedLength = 0;

	/** Times the contact stopped typing and started again before this node's message */
	int32 TypingPauses = 0;

	void ResetRunningState()
	{
		Phase = EHorrorPhoneChatPhase::Idle;
		Timer = 0.0f;
		Replies.Reset();
		PendingOption = INDEX_NONE;
		PendingText = FText::GetEmpty();
		TypedProgress = 0.0f;
		TypedLength = 0;
		TypingPauses = 0;
	}
};

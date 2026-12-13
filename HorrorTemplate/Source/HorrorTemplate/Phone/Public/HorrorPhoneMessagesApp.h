// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorPhoneApp.h"
#include "HorrorPhoneTypes.h"
#include "HorrorPhoneMessageTypes.h"
#include "HorrorPhoneMessagesApp.generated.h"

class UHorrorMessagesComponent;
class UHorrorPhoneWidget;

/**
 *  Messages app: the contacts list, then a chat with the chosen contact (bubbles, "typing...", the replies under
 *  the chat and the input field). The messages, conversations and unread counts live in UHorrorMessagesComponent
 *  (the player controller's "Messages"); this app only moves the selection and tells WBP_Phone what to draw
 *  (the Messages* events of UHorrorPhoneWidget).
 *  List: up / down = contact, Select = open the chat, Back = home screen.
 *  Chat: up / down = reply (no replies: scroll the chat), Select = send the reply, Back = the list.
 */
UCLASS(meta = (DisplayName = "Phone App: Messages"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Messages : public UHorrorPhoneApp
{
	GENERATED_BODY()

public:

	UHorrorPhoneApp_Messages();

	virtual void OnOpened_Implementation() override;
	virtual void OnClosed_Implementation() override;
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) override;
	virtual bool HandleSelect_Implementation() override;
	virtual bool HandleBack_Implementation() override;

	/** Unread messages of all contacts */
	virtual int32 GetBadgeCount_Implementation() const override;

	/** Opens the phone on this contact's chat (raises the phone and opens the app when needed) */
	UFUNCTION(BlueprintCallable, Category="App|Messages")
	bool OpenChat(UHorrorPhoneContact* Contact);

	/** The chat on the screen, null = the contacts list */
	UFUNCTION(BlueprintPure, Category="App|Messages")
	UHorrorPhoneContact* GetOpenChat() const { return ChatContact; }

	/** The player controller's Messages component */
	UFUNCTION(BlueprintPure, Category="App|Messages")
	UHorrorMessagesComponent* GetMessages() const;

protected:

	UFUNCTION()
	void HandleMessageAdded(UHorrorPhoneContact* Contact, const FHorrorPhoneMessage& Message);

	UFUNCTION()
	void HandleChatChanged(UHorrorPhoneContact* Contact);

	UFUNCTION()
	void HandlePhoneModeChanged(EHorrorPhoneMode NewMode);

private:

	/** The chat on the screen (null = the list) */
	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneContact> ChatContact;

	/** The list as last shown (its order) */
	UPROPERTY(Transient)
	TArray<FHorrorPhoneContactView> ShownContacts;

	/** The replies as last shown */
	UPROPERTY(Transient)
	TArray<FHorrorPhoneReplyView> ShownReplies;

	int32 ContactIndex = 0;
	int32 ReplyIndex = 0;
	bool bOpen = false;

	UPROPERTY(Transient)
	TObjectPtr<UHorrorMessagesComponent> BoundMessages;

	UHorrorPhoneWidget* GetScreen() const;

	void BindEvents();
	void UnbindEvents();

	/** Rebuilds the list (keeps the selected contact selected) */
	void ShowContacts();

	/** Draws the whole chat of ChatContact */
	void ShowChat();

	/** Typing, replies, input field */
	void PushChatStatus();

	/** The phone UI is up with the chat on the screen: its messages are read */
	void MarkChatRead();
};

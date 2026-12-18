// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneMessagesApp.h"
#include "HorrorMessagesComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhoneWidget.h"
#include "HorrorPhone.h"
#include "GameFramework/Actor.h"

UHorrorPhoneApp_Messages::UHorrorPhoneApp_Messages()
{
	AppId = TEXT("Messages");
	DisplayName = NSLOCTEXT("HorrorPhone", "MessagesApp", "Messages");
	bCloseUp = true;
}

UHorrorMessagesComponent* UHorrorPhoneApp_Messages::GetMessages() const
{
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	const AActor* OwnerActor = PhoneComponent ? PhoneComponent->GetOwner() : nullptr;
	return OwnerActor ? OwnerActor->FindComponentByClass<UHorrorMessagesComponent>() : nullptr;
}

UHorrorPhoneWidget* UHorrorPhoneApp_Messages::GetScreen() const
{
	const AHorrorPhone* PhoneActor = GetPhone();
	return PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;
}

// ---------- app

void UHorrorPhoneApp_Messages::OnOpened_Implementation()
{
	bOpen = true;
	BindEvents();

	// opened by OpenChat: it draws the chat itself right after
	ChatContact = nullptr;
	ContactIndex = 0;
	ShowContacts();
}

void UHorrorPhoneApp_Messages::OnClosed_Implementation()
{
	bOpen = false;
	ChatContact = nullptr;
	ShownContacts.Reset();
	ShownReplies.Reset();

	if (UHorrorMessagesComponent* Messages = GetMessages())
	{
		Messages->SetViewedContact(nullptr);
	}

	UnbindEvents();
}

bool UHorrorPhoneApp_Messages::HandleNavigate_Implementation(FIntPoint Direction)
{
	if (Direction.Y == 0)
	{
		return false;
	}

	UHorrorPhoneWidget* Widget = GetScreen();

	// the list: up = the contact above
	if (!ChatContact)
	{
		const int32 NewIndex = FMath::Clamp(ContactIndex - Direction.Y, 0, FMath::Max(ShownContacts.Num() - 1, 0));
		if (NewIndex == ContactIndex || ShownContacts.IsEmpty())
		{
			return false;
		}

		ContactIndex = NewIndex;
		if (Widget)
		{
			Widget->MessagesContactSelected(ContactIndex);
		}
		return true;
	}

	// the chat with nothing to answer: scroll it
	if (ShownReplies.IsEmpty())
	{
		if (Widget)
		{
			Widget->MessagesScroll(Direction.Y);
		}
		return false;
	}

	// past the first / last reply: scroll the chat (older messages above the replies)
	const int32 NewReply = FMath::Clamp(ReplyIndex - Direction.Y, 0, ShownReplies.Num() - 1);
	if (NewReply == ReplyIndex)
	{
		if (Widget)
		{
			Widget->MessagesScroll(Direction.Y);
		}
		return false;
	}

	ReplyIndex = NewReply;
	PushChatStatus();
	return true;
}

bool UHorrorPhoneApp_Messages::HandleSelect_Implementation()
{
	if (!ChatContact)
	{
		return ShownContacts.IsValidIndex(ContactIndex) && OpenChat(ShownContacts[ContactIndex].Contact);
	}

	UHorrorMessagesComponent* Messages = GetMessages();
	if (!Messages || !ShownReplies.IsValidIndex(ReplyIndex) || ShownReplies[ReplyIndex].bLocked)
	{
		return false;
	}

	return Messages->ChooseReply(ChatContact, ShownReplies[ReplyIndex].OptionIndex);
}

bool UHorrorPhoneApp_Messages::HandleBack_Implementation()
{
	if (!ChatContact)
	{
		// close the app
		return false;
	}

	// keep the chat's contact selected on the list
	const UHorrorPhoneContact* LeftContact = ChatContact;
	ChatContact = nullptr;
	ShownReplies.Reset();

	if (UHorrorMessagesComponent* Messages = GetMessages())
	{
		Messages->SetViewedContact(nullptr);
	}

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->PlayPageTransition();
	}
	ShowContacts();

	const int32 LeftIndex = ShownContacts.IndexOfByPredicate([LeftContact](const FHorrorPhoneContactView& View) { return View.Contact == LeftContact; });
	if (LeftIndex != INDEX_NONE && LeftIndex != ContactIndex)
	{
		ContactIndex = LeftIndex;
		if (UHorrorPhoneWidget* Widget = GetScreen())
		{
			Widget->MessagesContactSelected(ContactIndex);
		}
	}
	return true;
}

int32 UHorrorPhoneApp_Messages::GetBadgeCount_Implementation() const
{
	const UHorrorMessagesComponent* Messages = GetMessages();
	return Messages ? Messages->GetUnreadCount() : 0;
}

bool UHorrorPhoneApp_Messages::OpenChat(UHorrorPhoneContact* Contact)
{
	UHorrorMessagesComponent* Messages = GetMessages();
	if (!Contact || !Messages || !Messages->IsContactRevealed(Contact))
	{
		return false;
	}

	// raises the phone (also from the Torch hold) and opens this app when it isn't open
	UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	if (!PhoneComponent || !PhoneComponent->OpenApp(GetAppId()) || !bOpen)
	{
		return false;
	}

	ChatContact = Contact;
	ReplyIndex = 0;
	ShownReplies.Reset();

	const int32 ListIndex = ShownContacts.IndexOfByPredicate([Contact](const FHorrorPhoneContactView& View) { return View.Contact == Contact; });
	if (ListIndex != INDEX_NONE)
	{
		ContactIndex = ListIndex;
	}

	Messages->SetViewedContact(Contact);
	MarkChatRead();
	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->PlayPageTransition();
	}
	ShowChat();
	PushChatStatus();
	return true;
}

// ---------- events of the Messages component / the phone

void UHorrorPhoneApp_Messages::BindEvents()
{
	UnbindEvents();

	if (UHorrorMessagesComponent* Messages = GetMessages())
	{
		Messages->OnMessageAdded.AddDynamic(this, &UHorrorPhoneApp_Messages::HandleMessageAdded);
		Messages->OnChatChanged.AddDynamic(this, &UHorrorPhoneApp_Messages::HandleChatChanged);
		BoundMessages = Messages;
	}

	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->OnModeChanged.AddDynamic(this, &UHorrorPhoneApp_Messages::HandlePhoneModeChanged);
	}
}

void UHorrorPhoneApp_Messages::UnbindEvents()
{
	if (UHorrorMessagesComponent* Messages = BoundMessages.Get())
	{
		Messages->OnMessageAdded.RemoveDynamic(this, &UHorrorPhoneApp_Messages::HandleMessageAdded);
		Messages->OnChatChanged.RemoveDynamic(this, &UHorrorPhoneApp_Messages::HandleChatChanged);
	}
	BoundMessages = nullptr;

	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->OnModeChanged.RemoveDynamic(this, &UHorrorPhoneApp_Messages::HandlePhoneModeChanged);
	}
}

void UHorrorPhoneApp_Messages::HandleMessageAdded(UHorrorPhoneContact* Contact, const FHorrorPhoneMessage& Message)
{
	if (!bOpen)
	{
		return;
	}

	if (!ChatContact)
	{
		ShowContacts();
		return;
	}

	if (Contact == ChatContact)
	{
		if (UHorrorPhoneWidget* Widget = GetScreen())
		{
			Widget->MessagesMessageAdded(Message);
		}
		MarkChatRead();
	}
}

void UHorrorPhoneApp_Messages::HandleChatChanged(UHorrorPhoneContact* Contact)
{
	if (!bOpen)
	{
		return;
	}

	if (!ChatContact)
	{
		ShowContacts();
		return;
	}

	// null = everything changed (a save was loaded): draw the chat again
	if (!Contact)
	{
		const UHorrorMessagesComponent* Messages = GetMessages();
		if (!Messages || !Messages->IsContactRevealed(ChatContact))
		{
			ChatContact = nullptr;
			ShownReplies.Reset();
			ShowContacts();
			return;
		}

		ShowChat();
		PushChatStatus();
		return;
	}

	if (Contact == ChatContact)
	{
		PushChatStatus();
	}
}

void UHorrorPhoneApp_Messages::HandlePhoneModeChanged(EHorrorPhoneMode NewMode)
{
	// back from the Torch hold on the open chat: what came meanwhile is read now
	if (bOpen && ChatContact && NewMode == EHorrorPhoneMode::Using)
	{
		MarkChatRead();
	}
}

// ---------- drawing

void UHorrorPhoneApp_Messages::ShowContacts()
{
	const UHorrorMessagesComponent* Messages = GetMessages();

	const UHorrorPhoneContact* Selected = ShownContacts.IsValidIndex(ContactIndex) ? ShownContacts[ContactIndex].Contact.Get() : nullptr;
	ShownContacts = Messages ? Messages->GetContactViews() : TArray<FHorrorPhoneContactView>();

	// the same contact stays selected when the list order changes (a new message moves a chat up)
	const int32 SelectedIndex = Selected ? ShownContacts.IndexOfByPredicate([Selected](const FHorrorPhoneContactView& View) { return View.Contact == Selected; }) : INDEX_NONE;
	ContactIndex = SelectedIndex != INDEX_NONE ? SelectedIndex : FMath::Clamp(ContactIndex, 0, FMath::Max(ShownContacts.Num() - 1, 0));

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->MessagesShowContacts(ShownContacts, ContactIndex);
	}
}

void UHorrorPhoneApp_Messages::ShowChat()
{
	const UHorrorMessagesComponent* Messages = GetMessages();
	UHorrorPhoneWidget* Widget = GetScreen();
	if (!Messages || !Widget || !ChatContact)
	{
		return;
	}

	FHorrorPhoneContactView View;
	Messages->GetContactView(ChatContact, View);
	Widget->MessagesShowChat(View, Messages->GetChatMessages(ChatContact));
}

void UHorrorPhoneApp_Messages::PushChatStatus()
{
	const UHorrorMessagesComponent* Messages = GetMessages();
	if (!Messages || !ChatContact)
	{
		return;
	}

	const TArray<FHorrorPhoneReplyView> NewReplies = Messages->GetReplies(ChatContact);

	// new replies: start on the first one that can be sent
	const bool bSameReplies = NewReplies.Num() == ShownReplies.Num() && [&NewReplies, this]()
	{
		for (int32 Index = 0; Index < NewReplies.Num(); ++Index)
		{
			if (NewReplies[Index].OptionIndex != ShownReplies[Index].OptionIndex || !NewReplies[Index].Text.EqualTo(ShownReplies[Index].Text))
			{
				return false;
			}
		}
		return true;
	}();

	if (!bSameReplies)
	{
		ShownReplies = NewReplies;
		const int32 FirstFree = ShownReplies.IndexOfByPredicate([](const FHorrorPhoneReplyView& Reply) { return !Reply.bLocked; });
		ReplyIndex = FirstFree != INDEX_NONE ? FirstFree : 0;
	}
	ReplyIndex = FMath::Clamp(ReplyIndex, 0, FMath::Max(ShownReplies.Num() - 1, 0));

	if (UHorrorPhoneWidget* Widget = GetScreen())
	{
		Widget->MessagesStatusChanged(Messages->IsContactTyping(ChatContact), ShownReplies, ShownReplies.IsEmpty() ? INDEX_NONE : ReplyIndex, Messages->GetTypedText(ChatContact));
	}
}

void UHorrorPhoneApp_Messages::MarkChatRead()
{
	UHorrorMessagesComponent* Messages = GetMessages();
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();

	if (Messages && ChatContact && PhoneComponent && PhoneComponent->IsUIOpen() && Messages->GetUnreadCount() > 0)
	{
		Messages->MarkRead(ChatContact);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorMessagesComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhone.h"
#include "HorrorPhoneWidget.h"
#include "HorrorMainPlayerController.h"
#include "HorrorHUDWidget.h"
#include "HorrorSettings.h"
#include "HorrorGameplayTags.h"
#include "Dialogue/DialogueAction.h"
#include "Dialogue/DialogueAsset.h"
#include "Dialogue/DialogueRequirements.h"
#include "QuestFunctionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorTemplate.h"

UHorrorMessagesComponent::UHorrorMessagesComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	PlayerSpeakerName = NSLOCTEXT("HorrorPhone", "PlayerSpeaker", "Me");
}

UHorrorMessagesComponent* UHorrorMessagesComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? PlayerController->FindComponentByClass<UHorrorMessagesComponent>() : nullptr;
}

bool UHorrorMessagesComponent::StartPhoneConversationForPlayer(const UObject* WorldContextObject, UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, bool bReplaceRunning)
{
	UHorrorMessagesComponent* PlayerMessages = Get(WorldContextObject);
	return PlayerMessages && PlayerMessages->StartPhoneConversation(Contact, Conversation, bReplaceRunning);
}

void UHorrorMessagesComponent::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(NotificationSound, &UHorrorProjectSettings::MessageNotificationSound);
	HorrorDefaultSounds::Fill(ReceivedSound, &UHorrorProjectSettings::MessageReceivedSound);
	HorrorDefaultSounds::Fill(SentSound, &UHorrorProjectSettings::MessageSentSound);

	for (UHorrorPhoneContact* KnownContact : Contacts)
	{
		if (KnownContact && KnownContact->bKnownFromStart)
		{
			EnsureThread(KnownContact);
		}
	}

	// quest moments (muted by the quest log while a save is restored)
	const AActor* OwnerActor = GetOwner();
	if (UHorrorQuestManagerComponent* QuestLog = OwnerActor ? OwnerActor->FindComponentByClass<UHorrorQuestManagerComponent>() : nullptr)
	{
		QuestLog->OnQuestMoment.AddUObject(this, &UHorrorMessagesComponent::HandleQuestMoment);
		BoundQuestLog = QuestLog;
	}
}

void UHorrorMessagesComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHorrorQuestManagerComponent* QuestLog = BoundQuestLog.Get())
	{
		QuestLog->OnQuestMoment.RemoveAll(this);
	}
	BoundQuestLog.Reset();

	Super::EndPlay(EndPlayReason);
}

void UHorrorMessagesComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// a dead phone gets nothing: every chat waits until it is charged again
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorPhoneComponent* PhoneComponent = PlayerController ? PlayerController->GetPhone() : nullptr;
	if (PhoneComponent && PhoneComponent->IsBatteryDead())
	{
		return;
	}

	// by index: the flow may add chats (an option's action starting another conversation)
	for (int32 Index = 0; Index < Threads.Num(); ++Index)
	{
		switch (Threads[Index].Phase)
		{
		case EHorrorPhoneChatPhase::Waiting:
			Threads[Index].Timer -= DeltaTime;
			if (Threads[Index].Timer <= 0.0f)
			{
				const FDialogueNode* Node = GetThreadNode(Index);
				const float Letters = Node ? static_cast<float>(Node->Text.ToString().Len()) : 0.0f;

				Threads[Index].Phase = EHorrorPhoneChatPhase::ContactTyping;
				Threads[Index].Timer = FMath::Clamp(Letters / FMath::Max(ContactTypingSpeed, 1.0f), MinTypingTime, FMath::Max(MinTypingTime, MaxTypingTime));
				NotifyChatChanged(Index);
			}
			break;

		case EHorrorPhoneChatPhase::ContactTyping:
			Threads[Index].Timer -= DeltaTime;
			if (Threads[Index].Timer <= 0.0f)
			{
				// hesitation: "typing..." goes away, then comes back (Waiting types the message again)
				if (Threads[Index].TypingPauses < MaxTypingPauses && FMath::FRand() < TypingPauseChance)
				{
					++Threads[Index].TypingPauses;
					Threads[Index].Phase = EHorrorPhoneChatPhase::Waiting;
					Threads[Index].Timer = FMath::FRandRange(TypingPauseMin, FMath::Max(TypingPauseMin, TypingPauseMax));
					NotifyChatChanged(Index);
				}
				else
				{
					DeliverNode(Index);
				}
			}
			break;

		case EHorrorPhoneChatPhase::PlayerTyping:
		{
			FHorrorPhoneThread& Thread = Threads[Index];
			const int32 FullLength = Thread.PendingText.ToString().Len();

			Thread.TypedProgress += DeltaTime * FMath::Max(PlayerTypingSpeed, 1.0f);
			const int32 NewLength = FMath::Min(FMath::FloorToInt(Thread.TypedProgress), FullLength);

			if (NewLength >= FullLength)
			{
				Thread.TypedLength = FullLength;
				Thread.Phase = EHorrorPhoneChatPhase::Sending;
				Thread.Timer = SendPause;
				NotifyChatChanged(Index);
			}
			else if (NewLength != Thread.TypedLength)
			{
				Thread.TypedLength = NewLength;
				NotifyChatChanged(Index);
			}
			break;
		}

		case EHorrorPhoneChatPhase::Sending:
			Threads[Index].Timer -= DeltaTime;
			if (Threads[Index].Timer <= 0.0f)
			{
				SendPending(Index);
			}
			break;

		case EHorrorPhoneChatPhase::Idle:
		case EHorrorPhoneChatPhase::WaitingReply:
			break;
		}
	}
}

// ---------- chats

int32 UHorrorMessagesComponent::FindThread(const UHorrorPhoneContact* Contact) const
{
	if (!Contact)
	{
		return INDEX_NONE;
	}

	// by path: a loaded save holds the contacts as soft references
	const FSoftObjectPath ContactPath(Contact);
	return Threads.IndexOfByPredicate([&ContactPath](const FHorrorPhoneThread& Thread) { return Thread.Contact.ToSoftObjectPath() == ContactPath; });
}

int32 UHorrorMessagesComponent::EnsureThread(UHorrorPhoneContact* Contact)
{
	if (!Contact)
	{
		return INDEX_NONE;
	}

	const int32 Existing = FindThread(Contact);
	if (Existing != INDEX_NONE)
	{
		return Existing;
	}

	const int32 Index = Threads.AddDefaulted();
	Threads[Index].Contact = Contact;
	Threads[Index].Messages = Contact->History;
	Threads[Index].LastActivity = ++ActivityCounter;

	NotifyChatChanged(Index);
	return Index;
}

UHorrorPhoneContact* UHorrorMessagesComponent::GetThreadContact(int32 Index) const
{
	return Threads.IsValidIndex(Index) ? Threads[Index].Contact.LoadSynchronous() : nullptr;
}

UDialogueAsset* UHorrorMessagesComponent::GetThreadDialogue(int32 Index) const
{
	return Threads.IsValidIndex(Index) && !Threads[Index].Dialogue.IsNull() ? Threads[Index].Dialogue.LoadSynchronous() : nullptr;
}

const FDialogueNode* UHorrorMessagesComponent::GetThreadNode(int32 Index) const
{
	const UDialogueAsset* Conversation = GetThreadDialogue(Index);
	return Conversation ? Conversation->FindNode(Threads[Index].NodeId) : nullptr;
}

FDialogueSystemContext UHorrorMessagesComponent::MakeContext() const
{
	// tag conditions read the controller (IDialogueStateProvider: the quest log's story tags)
	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());

	FDialogueSystemContext Context;
	Context.PlayerController = PlayerController;
	Context.Player = PlayerController ? PlayerController->GetPawn() : nullptr;
	Context.Speaker = GetOwner();
	return Context;
}

bool UHorrorMessagesComponent::IsPlayerNode(const FDialogueNode& Node) const
{
	return !PlayerSpeakerName.IsEmpty() && Node.SpeakerName.ToString().Equals(PlayerSpeakerName.ToString(), ESearchCase::IgnoreCase);
}

bool UHorrorMessagesComponent::IsSilentReply(const FText& Text)
{
	const FString Trimmed = Text.ToString().TrimStartAndEnd();
	return Trimmed.IsEmpty() || (Trimmed.StartsWith(TEXT("[")) && Trimmed.EndsWith(TEXT("]")));
}

// ---------- scripting

bool UHorrorMessagesComponent::StartPhoneConversation(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, bool bReplaceRunning)
{
	if (!Contact || !Conversation)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Messages: Start Phone Conversation needs a contact and a conversation."));
		return false;
	}

	const int32 Index = EnsureThread(Contact);

	if (!Threads[Index].Dialogue.IsNull())
	{
		if (!bReplaceRunning)
		{
			return false;
		}

		// the old conversation is simply dropped
		Threads[Index].ResetRunningState();
	}

	const FName StartId = Conversation->PickStartingNode(MakeContext());
	if (StartId.IsNone())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Messages: '%s' has no available start node."), *GetNameSafe(Conversation));
		Threads[Index].Dialogue.Reset();
		Threads[Index].NodeId = NAME_None;
		NotifyChatChanged(Index);
		return false;
	}

	Threads[Index].Dialogue = Conversation;
	EnterNode(Index, StartId);
	return true;
}

void UHorrorMessagesComponent::StopPhoneConversation(UHorrorPhoneContact* Contact)
{
	const int32 Index = FindThread(Contact);
	if (Index != INDEX_NONE && !Threads[Index].Dialogue.IsNull())
	{
		FinishConversation(Index, /*bReachedEnd*/ false);
	}
}

bool UHorrorMessagesComponent::IsConversationRunning(const UHorrorPhoneContact* Contact) const
{
	const int32 Index = FindThread(Contact);
	return Index != INDEX_NONE && !Threads[Index].Dialogue.IsNull();
}

void UHorrorMessagesComponent::RevealContact(UHorrorPhoneContact* Contact)
{
	EnsureThread(Contact);
}

bool UHorrorMessagesComponent::IsContactRevealed(const UHorrorPhoneContact* Contact) const
{
	return FindThread(Contact) != INDEX_NONE;
}

void UHorrorMessagesComponent::AddMessage(UHorrorPhoneContact* Contact, EHorrorMessageSender Sender, FText Text, bool bNotify)
{
	const int32 Index = EnsureThread(Contact);
	if (Index != INDEX_NONE && !Text.IsEmpty())
	{
		PushMessage(Index, Sender, Text, bNotify);
	}
}

// ---------- views

bool UHorrorMessagesComponent::GetContactView(const UHorrorPhoneContact* Contact, FHorrorPhoneContactView& OutView) const
{
	const int32 Index = FindThread(Contact);
	UHorrorPhoneContact* ThreadContact = GetThreadContact(Index);
	if (!ThreadContact)
	{
		return false;
	}

	const FHorrorPhoneThread& Thread = Threads[Index];

	OutView = FHorrorPhoneContactView();
	OutView.Contact = ThreadContact;
	OutView.DisplayName = ThreadContact->DisplayName;
	OutView.Avatar = ThreadContact->Avatar.LoadSynchronous();
	OutView.UnreadCount = Thread.UnreadCount;
	OutView.bTyping = Thread.Phase == EHorrorPhoneChatPhase::ContactTyping;

	if (!Thread.Messages.IsEmpty())
	{
		const FHorrorPhoneMessage& Last = Thread.Messages.Last();
		OutView.LastMessage = Last.Text;
		OutView.LastTime = Last.Time;
		OutView.bLastFromPlayer = Last.Sender == EHorrorMessageSender::Player;
	}
	return true;
}

TArray<FHorrorPhoneContactView> UHorrorMessagesComponent::GetContactViews() const
{
	TArray<int32> Order;
	for (int32 Index = 0; Index < Threads.Num(); ++Index)
	{
		Order.Add(Index);
	}
	Order.Sort([this](int32 A, int32 B) { return Threads[A].LastActivity > Threads[B].LastActivity; });

	TArray<FHorrorPhoneContactView> Views;
	for (const int32 Index : Order)
	{
		FHorrorPhoneContactView View;
		if (GetContactView(GetThreadContact(Index), View))
		{
			Views.Add(View);
		}
	}
	return Views;
}

TArray<FHorrorPhoneMessage> UHorrorMessagesComponent::GetChatMessages(const UHorrorPhoneContact* Contact) const
{
	const int32 Index = FindThread(Contact);
	return Index != INDEX_NONE ? Threads[Index].Messages : TArray<FHorrorPhoneMessage>();
}

TArray<FHorrorPhoneReplyView> UHorrorMessagesComponent::GetReplies(const UHorrorPhoneContact* Contact) const
{
	const int32 Index = FindThread(Contact);
	if (Index == INDEX_NONE || Threads[Index].Phase != EHorrorPhoneChatPhase::WaitingReply)
	{
		return TArray<FHorrorPhoneReplyView>();
	}
	return Threads[Index].Replies;
}

bool UHorrorMessagesComponent::IsContactTyping(const UHorrorPhoneContact* Contact) const
{
	const int32 Index = FindThread(Contact);
	return Index != INDEX_NONE && Threads[Index].Phase == EHorrorPhoneChatPhase::ContactTyping;
}

FText UHorrorMessagesComponent::GetTypedText(const UHorrorPhoneContact* Contact) const
{
	const int32 Index = FindThread(Contact);
	if (Index == INDEX_NONE)
	{
		return FText::GetEmpty();
	}

	const FHorrorPhoneThread& Thread = Threads[Index];
	if (Thread.Phase != EHorrorPhoneChatPhase::PlayerTyping && Thread.Phase != EHorrorPhoneChatPhase::Sending)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(Thread.PendingText.ToString().Left(Thread.TypedLength));
}

int32 UHorrorMessagesComponent::GetUnreadCount() const
{
	int32 Total = 0;
	for (const FHorrorPhoneThread& Thread : Threads)
	{
		Total += Thread.UnreadCount;
	}
	return Total;
}

void UHorrorMessagesComponent::MarkRead(UHorrorPhoneContact* Contact)
{
	const int32 Index = FindThread(Contact);
	if (Index == INDEX_NONE || Threads[Index].UnreadCount == 0)
	{
		return;
	}

	Threads[Index].UnreadCount = 0;
	RefreshPhoneBadges();
	NotifyChatChanged(Index);
}

void UHorrorMessagesComponent::SetViewedContact(UHorrorPhoneContact* Contact)
{
	ViewedContact = Contact;
}

// ---------- conversation flow

void UHorrorMessagesComponent::EnterNode(int32 Index, FName NodeId)
{
	const UDialogueAsset* Conversation = GetThreadDialogue(Index);
	const FDialogueNode* Node = Conversation && !NodeId.IsNone() ? Conversation->FindNode(NodeId) : nullptr;
	if (!Node)
	{
		FinishConversation(Index, /*bReachedEnd*/ true);
		return;
	}

	FHorrorPhoneThread& Thread = Threads[Index];
	Thread.ResetRunningState();
	Thread.NodeId = NodeId;
	Thread.bNodeDelivered = false;

	// no message: straight to the flow (a branch, or a Choice with only answers)
	if (Node->Text.IsEmpty())
	{
		DeliverNode(Index);
		return;
	}

	if (IsPlayerNode(*Node))
	{
		// the player's own line: typed into the input field, then sent
		Thread.Phase = EHorrorPhoneChatPhase::PlayerTyping;
		Thread.PendingOption = INDEX_NONE;
		Thread.PendingText = Node->Text;
	}
	else
	{
		Thread.Phase = EHorrorPhoneChatPhase::Waiting;
		Thread.Timer = ReplyDelay;
	}

	NotifyChatChanged(Index);
}

void UHorrorMessagesComponent::DeliverNode(int32 Index)
{
	const FDialogueNode* Node = GetThreadNode(Index);
	if (!Node)
	{
		FinishConversation(Index, /*bReachedEnd*/ true);
		return;
	}

	const FText NodeText = Node->Text;
	const EHorrorMessageSender Sender = IsPlayerNode(*Node) ? EHorrorMessageSender::Player : EHorrorMessageSender::Contact;
	const FName NodeBefore = Threads[Index].NodeId;

	Threads[Index].ResetRunningState();
	Threads[Index].bNodeDelivered = true;

	if (!NodeText.IsEmpty())
	{
		PushMessage(Index, Sender, NodeText, /*bNotify*/ true);
	}

	// something reacting to the message may have moved this chat on (a new conversation)
	if (Threads[Index].NodeId != NodeBefore || !Threads[Index].bNodeDelivered)
	{
		return;
	}

	AfterDelivered(Index);
}

void UHorrorMessagesComponent::AfterDelivered(int32 Index)
{
	const UDialogueAsset* Conversation = GetThreadDialogue(Index);
	const FDialogueNode* Node = GetThreadNode(Index);
	if (!Conversation || !Node)
	{
		FinishConversation(Index, /*bReachedEnd*/ true);
		return;
	}

	switch (Node->Flow)
	{
	case EDialogueFlow::Continue:
		EnterNode(Index, Conversation->PickNextNode(Node->NextNodes, MakeContext()));
		break;

	case EDialogueFlow::Choice:
	{
		const FDialogueSystemContext Context = MakeContext();

		TArray<FHorrorPhoneReplyView> NewReplies;
		for (int32 OptionIndex = 0; OptionIndex < Node->Options.Num(); ++OptionIndex)
		{
			const EDialogueOptionState State = Node->Options[OptionIndex].GetState(Context);
			if (State == EDialogueOptionState::Hidden)
			{
				continue;
			}

			FHorrorPhoneReplyView& Reply = NewReplies.AddDefaulted_GetRef();
			Reply.OptionIndex = OptionIndex;
			Reply.Text = Node->Options[OptionIndex].Text;
			Reply.bLocked = State == EDialogueOptionState::Locked;
		}

		if (!NewReplies.ContainsByPredicate([](const FHorrorPhoneReplyView& Reply) { return !Reply.bLocked; }))
		{
			FinishConversation(Index, /*bReachedEnd*/ true);
			return;
		}

		Threads[Index].Replies = MoveTemp(NewReplies);
		Threads[Index].Phase = EHorrorPhoneChatPhase::WaitingReply;
		NotifyChatChanged(Index);
		break;
	}

	case EDialogueFlow::End:
	default:
		FinishConversation(Index, /*bReachedEnd*/ true);
		break;
	}
}

bool UHorrorMessagesComponent::ChooseReply(UHorrorPhoneContact* Contact, int32 OptionIndex)
{
	const int32 Index = FindThread(Contact);
	if (Index == INDEX_NONE || Threads[Index].Phase != EHorrorPhoneChatPhase::WaitingReply)
	{
		return false;
	}

	FHorrorPhoneThread& Thread = Threads[Index];
	const FHorrorPhoneReplyView* Reply = Thread.Replies.FindByPredicate([OptionIndex](const FHorrorPhoneReplyView& View) { return View.OptionIndex == OptionIndex; });
	if (!Reply || Reply->bLocked)
	{
		return false;
	}

	const FText ReplyText = Reply->Text;
	Thread.ResetRunningState();
	Thread.PendingOption = OptionIndex;
	Thread.PendingText = ReplyText;

	// "[Don't answer]": nothing to type
	if (IsSilentReply(ReplyText))
	{
		SendPending(Index);
		return true;
	}

	Thread.Phase = EHorrorPhoneChatPhase::PlayerTyping;
	NotifyChatChanged(Index);
	return true;
}

void UHorrorMessagesComponent::SendPending(int32 Index)
{
	const int32 OptionIndex = Threads[Index].PendingOption;
	const FText Text = Threads[Index].PendingText;

	// the player's own line of a node
	if (OptionIndex == INDEX_NONE)
	{
		DeliverNode(Index);
		return;
	}

	UDialogueAsset* Conversation = GetThreadDialogue(Index);
	const FDialogueNode* Node = GetThreadNode(Index);
	if (!Conversation || !Node || !Node->Options.IsValidIndex(OptionIndex))
	{
		FinishConversation(Index, /*bReachedEnd*/ true);
		return;
	}

	// copies: the actions may change the chat (and the next node is picked after them, they may grant tags)
	const FDialogueOption& Option = Node->Options[OptionIndex];
	const TArray<FDialogueBranch> Candidates = Option.NextNodes;
	const TArray<TObjectPtr<UDialogueAction>> Actions = Option.Actions;
	const FName NodeBefore = Threads[Index].NodeId;
	const TSoftObjectPtr<UDialogueAsset> DialogueBefore = Threads[Index].Dialogue;

	Threads[Index].ResetRunningState();

	if (!IsSilentReply(Text))
	{
		PushMessage(Index, EHorrorMessageSender::Player, Text, /*bNotify*/ false);
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	for (UDialogueAction* Action : Actions)
	{
		if (Action)
		{
			Action->Run(PlayerController, GetOwner(), GetWorld());
		}
	}

	// an action ended this conversation or started another one
	if (Threads[Index].NodeId != NodeBefore || Threads[Index].Dialogue != DialogueBefore || Threads[Index].Phase != EHorrorPhoneChatPhase::Idle)
	{
		return;
	}

	EnterNode(Index, Conversation->PickNextNode(Candidates, MakeContext()));
}

void UHorrorMessagesComponent::FinishConversation(int32 Index, bool bReachedEnd)
{
	if (!Threads.IsValidIndex(Index))
	{
		return;
	}

	UDialogueAsset* Conversation = GetThreadDialogue(Index);
	UHorrorPhoneContact* Contact = GetThreadContact(Index);

	Threads[Index].ResetRunningState();
	Threads[Index].Dialogue.Reset();
	Threads[Index].NodeId = NAME_None;
	Threads[Index].bNodeDelivered = false;

	NotifyChatChanged(Index);

	if (bReachedEnd && Conversation)
	{
		ReportPhoneEvent(HorrorTags::Event_Phone_ConversationFinished, Index);
		OnConversationFinished.Broadcast(Contact, Conversation);
	}
}

void UHorrorMessagesComponent::ResumeThread(int32 Index)
{
	Threads[Index].ResetRunningState();

	if (Threads[Index].Dialogue.IsNull())
	{
		return;
	}

	// the conversation asset or its node is gone (edited since the save): drop it quietly
	if (!GetThreadNode(Index))
	{
		Threads[Index].Dialogue.Reset();
		Threads[Index].NodeId = NAME_None;
		Threads[Index].bNodeDelivered = false;
		return;
	}

	if (Threads[Index].bNodeDelivered)
	{
		// the message is in the history: show the replies again (a Continue node never waits delivered)
		AfterDelivered(Index);
	}
	else
	{
		// it was waiting / being typed: from the start of this message
		EnterNode(Index, Threads[Index].NodeId);
	}
}

void UHorrorMessagesComponent::OnSaveDataLoaded_Implementation()
{
	ViewedContact = nullptr;

	// a contact added to the game after this save was made
	for (UHorrorPhoneContact* KnownContact : Contacts)
	{
		if (KnownContact && KnownContact->bKnownFromStart)
		{
			EnsureThread(KnownContact);
		}
	}

	for (int32 Index = 0; Index < Threads.Num(); ++Index)
	{
		ResumeThread(Index);
	}

	RefreshPhoneBadges();
	OnChatChanged.Broadcast(nullptr);
}

// ---------- messages, notifications

void UHorrorMessagesComponent::PushMessage(int32 Index, EHorrorMessageSender Sender, const FText& Text, bool bNotify)
{
	FHorrorPhoneMessage Message;
	Message.Sender = Sender;
	Message.Text = Text;
	Message.Time = GetClockText();

	Threads[Index].Messages.Add(Message);
	Threads[Index].LastActivity = ++ActivityCounter;

	UHorrorPhoneContact* Contact = GetThreadContact(Index);

	if (Sender == EHorrorMessageSender::Player)
	{
		PlayMessageSound(SentSound);
	}
	else if (bNotify)
	{
		if (IsViewing(Index))
		{
			PlayMessageSound(ReceivedSound);
		}
		else
		{
			++Threads[Index].UnreadCount;
			PlayMessageSound(NotificationSound);
			ShowNotification(Index, Text);
			RefreshPhoneBadges();
		}

		ReportPhoneEvent(HorrorTags::Event_Phone_MessageReceived, Index);
	}

	OnMessageAdded.Broadcast(Contact, Message);
}

bool UHorrorMessagesComponent::IsViewing(int32 Index) const
{
	if (!ViewedContact || !Threads.IsValidIndex(Index) || Threads[Index].Contact.ToSoftObjectPath() != FSoftObjectPath(ViewedContact))
	{
		return false;
	}

	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;
	return Phone && Phone->IsUIOpen();
}

void UHorrorMessagesComponent::ShowNotification(int32 Index, const FText& Text) const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;

	// phone in the hand with the screen up: a banner on the phone, else on the HUD
	if (Phone && Phone->IsUIOpen())
	{
		const AHorrorPhone* PhoneActor = Phone->GetPhone();
		UHorrorPhoneWidget* Widget = PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;

		FHorrorPhoneContactView View;
		if (Widget && GetContactView(GetThreadContact(Index), View))
		{
			Widget->MessageNotification(View, Text);
		}
		return;
	}

	if (bShowHUDNotification && PlayerController)
	{
		const UHorrorPhoneContact* Contact = GetThreadContact(Index);
		if (UHorrorHUDWidget* HUD = PlayerController->GetHUDWidget())
		{
			HUD->QueuePhoneMessage(Contact ? Contact->DisplayName : FText::GetEmpty(), Text);
		}
	}
}

void UHorrorMessagesComponent::NotifyChatChanged(int32 Index)
{
	OnChatChanged.Broadcast(GetThreadContact(Index));
}

void UHorrorMessagesComponent::RefreshPhoneBadges() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;
	const AHorrorPhone* PhoneActor = Phone ? Phone->GetPhone() : nullptr;

	if (UHorrorPhoneWidget* Widget = PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr)
	{
		Widget->BadgesChanged();
	}
}

void UHorrorMessagesComponent::ReportPhoneEvent(const FGameplayTag& EventTag, int32 Index) const
{
	FGameplayTagContainer ContextTags;
	if (const UHorrorPhoneContact* Contact = GetThreadContact(Index))
	{
		if (Contact->ContactTag.IsValid())
		{
			ContextTags.AddTag(Contact->ContactTag);
		}
	}

	UQuestFunctionLibrary::ReportQuestEvent(this, EventTag, ContextTags, 1, GetOwner());
}

void UHorrorMessagesComponent::PlayMessageSound(USoundBase* Sound) const
{
	if (Sound)
	{
		// not a UI sound: it pauses with the game
		UGameplayStatics::PlaySound2D(this, Sound, 1.0f, 1.0f, 0.0f, nullptr, GetOwner(), /*bIsUISound*/ false);
	}
}

FText UHorrorMessagesComponent::GetClockText() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorPhoneComponent* Phone = PlayerController ? PlayerController->GetPhone() : nullptr;
	return Phone ? Phone->GetClockText() : FText::GetEmpty();
}

void UHorrorMessagesComponent::HandleQuestMoment(EQuestMonologueMoment Moment, const FGameplayTag& QuestTag, const FGameplayTag& StepTag)
{
	// copies: starting a conversation may run code that changes the list
	const TArray<FHorrorPhoneQuestConversation> Entries = QuestConversations;

	for (const FHorrorPhoneQuestConversation& Entry : Entries)
	{
		if (Entry.Moment != Moment || !QuestTag.MatchesTagExact(Entry.QuestTag))
		{
			continue;
		}

		if (Moment == EQuestMonologueMoment::StepEntered && !StepTag.MatchesTagExact(Entry.StepTag))
		{
			continue;
		}

		StartPhoneConversation(Entry.Contact, Entry.Conversation, /*bReplaceRunning*/ true);
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneCallComponent.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhoneMessageTypes.h"
#include "HorrorPhone.h"
#include "HorrorPhoneWidget.h"
#include "HorrorPhoneApp.h"
#include "HorrorMainPlayerController.h"
#include "HorrorConversationComponent.h"
#include "HorrorHUDWidget.h"
#include "HorrorSettings.h"
#include "HorrorGameplayTags.h"
#include "HorrorGameFlow.h"
#include "HorrorNoise.h"
#include "Dialogue/DialogueAsset.h"
#include "Dialogue/DialogueComponent.h"
#include "QuestFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorTemplate.h"

#define LOCTEXT_NAMESPACE "HorrorPhoneCalls"

UHorrorPhoneCallComponent::UHorrorPhoneCallComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

UHorrorPhoneCallComponent* UHorrorPhoneCallComponent::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? PlayerController->FindComponentByClass<UHorrorPhoneCallComponent>() : nullptr;
}

bool UHorrorPhoneCallComponent::StartPhoneCallForPlayer(const UObject* WorldContextObject, UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime, bool bCanDecline)
{
	UHorrorPhoneCallComponent* Calls = Get(WorldContextObject);
	return Calls && Calls->StartPhoneCall(Contact, Conversation, RingTime, bCanDecline);
}

void UHorrorPhoneCallComponent::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(RingSound, &UHorrorProjectSettings::CallRingSound);
	HorrorDefaultSounds::Fill(AnswerSound, &UHorrorProjectSettings::CallAnswerSound);
	HorrorDefaultSounds::Fill(HangUpSound, &UHorrorProjectSettings::CallHangUpSound);

	// the voice of every call: a dialogue speaker with no body (2D sounds, the view stays put)
	AActor* OwnerActor = GetOwner();
	if (OwnerActor && !CallSpeaker)
	{
		CallSpeaker = NewObject<UDialogueComponent>(OwnerActor, TEXT("PhoneCallSpeaker"));
		CallSpeaker->bFaceSpeaker = false;
		CallSpeaker->LookAtSocket = NAME_None;
		CallSpeaker->RegisterComponent();
	}
}

void UHorrorPhoneCallComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetCall();

	Super::EndPlay(EndPlayReason);
}

UHorrorPhoneComponent* UHorrorPhoneCallComponent::GetPhoneComponent() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	return PlayerController ? PlayerController->GetPhone() : nullptr;
}

UHorrorPhoneWidget* UHorrorPhoneCallComponent::GetScreen() const
{
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	const AHorrorPhone* PhoneActor = PhoneComponent ? PhoneComponent->GetPhone() : nullptr;
	return PhoneActor ? Cast<UHorrorPhoneWidget>(PhoneActor->GetScreenWidget()) : nullptr;
}

// ---------- calls

bool UHorrorPhoneCallComponent::StartPhoneCall(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime, bool bCanDecline)
{
	if (!Contact || !Conversation)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Start Phone Call: no contact (%s) or no conversation (%s)."), *GetNameSafe(Contact), *GetNameSafe(Conversation));
		return false;
	}

	if (State != EHorrorCallState::Idle)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Start Phone Call: %s can't call, another call is going on."), *GetNameSafe(Contact));
		return false;
	}

	// no phone yet in the story: nobody can call
	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	if (PhoneComponent && !PhoneComponent->IsPhoneAvailable())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Start Phone Call: %s can't call, the player has no phone (Set Phone Available)."), *GetNameSafe(Contact));
		return false;
	}

	// a dead phone or one on a charger: it rings once the phone can (Tick)
	if (PhoneComponent && !PhoneComponent->CanReceiveCalls())
	{
		QueueCall(Contact, Conversation, RingTime, bCanDecline);
		return true;
	}

	CurrentContact = Contact;
	CurrentConversation = Conversation;
	bCurrentCanDecline = bCanDecline;
	RingTimeLeft = RingTime > 0.0f ? RingTime : -1.0f;
	NextRingIn = 0.0f;
	RangAt = PhoneComponent ? PhoneComponent->GetClockText() : FText::GetEmpty();

	SetState(EHorrorCallState::Ringing);
	SetComponentTickEnabled(true);
	return true;
}

bool UHorrorPhoneCallComponent::AnswerCall()
{
	if (State != EHorrorCallState::Ringing)
	{
		return false;
	}

	// talking with someone in the room, or caught: it keeps ringing
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	const UHorrorConversationComponent* Conversation = PlayerController ? PlayerController->GetConversation() : nullptr;
	if (!Conversation || Conversation->IsInConversation() || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return false;
	}

	UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	if (!PhoneComponent || !PhoneComponent->BeginCallHold())
	{
		return false;
	}

	HideHUDBanner();
	PlayCallSound(AnswerSound);

	const UWorld* World = GetWorld();
	AnsweredAt = World ? World->GetTimeSeconds() : 0.0;
	ConnectTimeLeft = AnswerDelay;

	AddRecord(EHorrorCallResult::Answered);
	ReportCallEvent(HorrorTags::Event_Phone_CallAnswered);

	SetState(EHorrorCallState::Connecting);

	if (UHorrorPhoneWidget* Screen = GetScreen())
	{
		Screen->CallScreen(true, GetCallerView());
	}

	if (ConnectTimeLeft <= 0.0f)
	{
		StartTalking();
	}
	return true;
}

bool UHorrorPhoneCallComponent::DeclineCall()
{
	if (!CanDeclineCall())
	{
		return false;
	}

	PlayCallSound(HangUpSound);
	StopRinging(EHorrorCallResult::Declined);
	return true;
}

void UHorrorPhoneCallComponent::CancelCall()
{
	if (State == EHorrorCallState::Ringing)
	{
		StopRinging(EHorrorCallResult::Missed);
		return;
	}

	if (State == EHorrorCallState::InCall)
	{
		// ends the dialogue -> HandleConversationEnded finishes the call
		if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
		{
			if (Conversation->GetSpeaker() == CallSpeaker.Get())
			{
				Conversation->EndConversation();
			}
		}
	}

	if (IsInCall())
	{
		FinishCall();
	}
}

void UHorrorPhoneCallComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();

	switch (State)
	{
	case EHorrorCallState::Ringing:
	{
		// caught while it rings: nobody answers
		if (UHorrorGameFlowLibrary::IsGameOver(this))
		{
			StopRinging(EHorrorCallResult::Missed);
			return;
		}

		// the battery died / the phone went onto a charger while it rang: it rings again later
		if (PhoneComponent && !PhoneComponent->CanReceiveCalls())
		{
			UHorrorPhoneContact* WaitingContact = CurrentContact;
			UDialogueAsset* WaitingConversation = CurrentConversation;
			const float WaitingRingTime = FMath::Max(RingTimeLeft, 0.0f);
			const bool bWaitingCanDecline = bCurrentCanDecline;

			HideHUDBanner();
			PhoneComponent->SetVibrating(false);
			CurrentContact = nullptr;
			CurrentConversation = nullptr;
			SetState(EHorrorCallState::Idle);

			QueueCall(WaitingContact, WaitingConversation, WaitingRingTime, bWaitingCanDecline);
			return;
		}

		NextRingIn -= DeltaTime;
		if (NextRingIn <= 0.0f)
		{
			NextRingIn = RingInterval;
			Ring();
		}

		if (PhoneComponent)
		{
			// in the hand it buzzes; with the screen up it shows the call (the Phone app, whatever was open)
			PhoneComponent->SetVibrating(PhoneComponent->IsPhoneOut());

			if (PhoneComponent->IsUIOpen())
			{
				HideHUDBanner();

				const UHorrorPhoneApp* ShownApp = PhoneComponent->GetOpenApp();
				if (!ShownApp || ShownApp->GetAppId() != PhoneAppId)
				{
					PhoneComponent->OpenApp(PhoneAppId);
				}
			}
		}

		if (RingTimeLeft >= 0.0f)
		{
			RingTimeLeft -= DeltaTime;
			if (RingTimeLeft <= 0.0f)
			{
				StopRinging(EHorrorCallResult::Missed);
			}
		}
		break;
	}

	case EHorrorCallState::Connecting:
		// the battery died before the first line
		if (PhoneComponent && PhoneComponent->IsBatteryDead())
		{
			CancelCall();
			break;
		}

		ConnectTimeLeft -= DeltaTime;
		if (ConnectTimeLeft <= 0.0f)
		{
			StartTalking();
		}
		break;

	case EHorrorCallState::InCall:
		// the phone was taken away (no pawn, game over): the conversation ends on its own, this is the safety net
		if (PhoneComponent && !PhoneComponent->IsInCallMode())
		{
			CancelCall();
		}
		break;

	case EHorrorCallState::Idle:
		// a call waiting for the phone: it rings as soon as the phone can
		if (PendingContact && PendingConversation)
		{
			if (PhoneComponent && PhoneComponent->CanReceiveCalls() && !UHorrorGameFlowLibrary::IsGameOver(this))
			{
				UHorrorPhoneContact* WaitingContact = PendingContact;
				UDialogueAsset* WaitingConversation = PendingConversation;
				PendingContact = nullptr;
				PendingConversation = nullptr;

				StartPhoneCall(WaitingContact, WaitingConversation, PendingRingTime, bPendingCanDecline);
			}
			break;
		}

		SetComponentTickEnabled(false);
		break;
	}
}

void UHorrorPhoneCallComponent::QueueCall(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime, bool bCanDecline)
{
	PendingContact = Contact;
	PendingConversation = Conversation;
	PendingRingTime = RingTime;
	bPendingCanDecline = bCanDecline;

	// Idle ticks only while something waits
	SetComponentTickEnabled(true);
}

void UHorrorPhoneCallComponent::Ring()
{
	PlayCallSound(RingSound);

	if (RingNoiseLoudness > 0.0f)
	{
		const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
		if (APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr)
		{
			UHorrorNoiseLibrary::ReportNoise(this, Pawn->GetActorLocation(), RingNoiseLoudness, Pawn, TEXT("PhoneRing"));
		}
	}

	const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
	if (!PhoneComponent || !PhoneComponent->IsUIOpen())
	{
		ShowHUDBanner(LOCTEXT("Incoming", "Incoming call"));
	}
}

void UHorrorPhoneCallComponent::StopRinging(EHorrorCallResult Result)
{
	if (State != EHorrorCallState::Ringing)
	{
		return;
	}

	UHorrorPhoneContact* Contact = CurrentContact.Get();

	AddRecord(Result);
	if (Result == EHorrorCallResult::Declined)
	{
		ReportCallEvent(HorrorTags::Event_Phone_CallDeclined);
	}
	else
	{
		ReportCallEvent(HorrorTags::Event_Phone_CallMissed);
	}

	HideHUDBanner();
	if (Result == EHorrorCallResult::Missed)
	{
		const UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent();
		const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
		UHorrorHUDWidget* HUD = PlayerController ? PlayerController->GetHUDWidget() : nullptr;
		if (bShowHUDNotification && HUD && (!PhoneComponent || !PhoneComponent->IsUIOpen()))
		{
			// waits its turn in the HUD's banner queue and hides by itself
			HUD->QueueMissedCall(Contact ? Contact->DisplayName : LOCTEXT("Unknown", "Unknown"), LOCTEXT("Missed", "Missed call"));
		}
	}

	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->SetVibrating(false);
	}

	CurrentContact = nullptr;
	CurrentConversation = nullptr;
	SetState(EHorrorCallState::Idle);

	OnCallEnded.Broadcast(Contact, Result);
}

void UHorrorPhoneCallComponent::StartTalking()
{
	if (State != EHorrorCallState::Connecting)
	{
		return;
	}

	UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this);
	if (!Conversation || !CallSpeaker || !CurrentContact || !CurrentConversation)
	{
		FinishCall();
		return;
	}

	CallSpeaker->Dialogue = CurrentConversation;
	CallSpeaker->SpeakerName = CurrentContact->DisplayName;
	CallSpeaker->BabbleSound = CurrentContact->CallBabbleSound;
	CallSpeaker->BabblePitchRange = CurrentContact->CallBabblePitchRange;
	CallSpeaker->bFaceSpeaker = false;
	CallSpeaker->LookAtSocket = NAME_None;

	Conversation->OnConversationEnded.AddUniqueDynamic(this, &UHorrorPhoneCallComponent::HandleConversationEnded);

	SetState(EHorrorCallState::InCall);

	if (!Conversation->StartConversation(CallSpeaker))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Phone call: the conversation %s with %s did not start (no start node, or already talking)."),
			*GetNameSafe(CurrentConversation), *GetNameSafe(CurrentContact));
		FinishCall();
	}
}

void UHorrorPhoneCallComponent::HandleConversationEnded(UDialogueComponent* EndedSpeaker)
{
	if (EndedSpeaker == CallSpeaker.Get() && IsInCall())
	{
		FinishCall();
	}
}

void UHorrorPhoneCallComponent::FinishCall()
{
	if (!IsInCall())
	{
		return;
	}

	if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
	{
		Conversation->OnConversationEnded.RemoveDynamic(this, &UHorrorPhoneCallComponent::HandleConversationEnded);
	}

	UHorrorPhoneContact* Contact = CurrentContact.Get();

	PlayCallSound(HangUpSound);
	ReportCallEvent(HorrorTags::Event_Phone_CallFinished);

	if (UHorrorPhoneWidget* Screen = GetScreen())
	{
		Screen->CallScreen(false, GetCallerView());
	}

	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->EndCallHold();
	}

	CurrentContact = nullptr;
	CurrentConversation = nullptr;
	SetState(EHorrorCallState::Idle);

	OnCallEnded.Broadcast(Contact, EHorrorCallResult::Answered);
}

void UHorrorPhoneCallComponent::ResetCall()
{
	if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
	{
		Conversation->OnConversationEnded.RemoveDynamic(this, &UHorrorPhoneCallComponent::HandleConversationEnded);

		if (IsInCall() && Conversation->GetSpeaker() == CallSpeaker.Get())
		{
			Conversation->EndConversation();
		}
	}

	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->SetVibrating(false);
		PhoneComponent->EndCallHold();
	}

	HideHUDBanner();

	CurrentContact = nullptr;
	CurrentConversation = nullptr;
	PendingContact = nullptr;
	PendingConversation = nullptr;
	State = EHorrorCallState::Idle;
	SetComponentTickEnabled(false);
}

void UHorrorPhoneCallComponent::SetState(EHorrorCallState NewState)
{
	if (State == NewState)
	{
		return;
	}

	State = NewState;
	SetComponentTickEnabled(State != EHorrorCallState::Idle);
	OnCallStateChanged.Broadcast(State);
}

// ---------- log

void UHorrorPhoneCallComponent::AddRecord(EHorrorCallResult Result)
{
	FHorrorPhoneCallRecord& Record = RecentCalls.AddDefaulted_GetRef();
	Record.Contact = CurrentContact.Get();
	Record.Result = Result;
	Record.Time = RangAt;
	Record.bNew = Result == EHorrorCallResult::Missed;

	const int32 Extra = RecentCalls.Num() - FMath::Max(MaxRecentCalls, 1);
	if (Extra > 0)
	{
		RecentCalls.RemoveAt(0, Extra);
	}
}

TArray<FHorrorPhoneCallView> UHorrorPhoneCallComponent::GetRecentCalls() const
{
	TArray<FHorrorPhoneCallView> Views;
	for (int32 RecordIndex = RecentCalls.Num() - 1; RecordIndex >= 0; --RecordIndex)
	{
		const FHorrorPhoneCallRecord& Record = RecentCalls[RecordIndex];
		FHorrorPhoneCallView& View = Views.Add_GetRef(MakeView(Record.Contact.LoadSynchronous()));
		View.Result = Record.Result;
		View.Time = Record.Time;
		View.bNew = Record.bNew;
	}
	return Views;
}

int32 UHorrorPhoneCallComponent::GetNewMissedCount() const
{
	int32 Count = 0;
	for (const FHorrorPhoneCallRecord& Record : RecentCalls)
	{
		Count += Record.bNew ? 1 : 0;
	}
	return Count;
}

void UHorrorPhoneCallComponent::MarkCallsSeen()
{
	for (FHorrorPhoneCallRecord& Record : RecentCalls)
	{
		Record.bNew = false;
	}
}

FHorrorPhoneCallView UHorrorPhoneCallComponent::MakeView(const UHorrorPhoneContact* Contact) const
{
	FHorrorPhoneCallView View;
	View.Contact = const_cast<UHorrorPhoneContact*>(Contact);
	if (Contact)
	{
		View.DisplayName = Contact->DisplayName;
		View.Avatar = Contact->Avatar.LoadSynchronous();
	}
	else
	{
		View.DisplayName = LOCTEXT("Unknown", "Unknown");
	}
	return View;
}

FHorrorPhoneCallView UHorrorPhoneCallComponent::GetCallerView() const
{
	FHorrorPhoneCallView View = MakeView(CurrentContact.Get());
	View.Result = EHorrorCallResult::Answered;
	View.Time = RangAt;
	return View;
}

float UHorrorPhoneCallComponent::GetCallSeconds() const
{
	const UWorld* World = GetWorld();
	return IsInCall() && World ? static_cast<float>(World->GetTimeSeconds() - AnsweredAt) : 0.0f;
}

// ---------- feedback

void UHorrorPhoneCallComponent::ShowHUDBanner(const FText& Status)
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	UHorrorHUDWidget* HUD = PlayerController ? PlayerController->GetHUDWidget() : nullptr;
	if (!bShowHUDNotification || !HUD)
	{
		return;
	}

	HUD->ShowIncomingCall(CurrentContact ? CurrentContact->DisplayName : LOCTEXT("Unknown", "Unknown"), Status);
	bHUDBannerShown = true;
}

void UHorrorPhoneCallComponent::HideHUDBanner()
{
	if (!bHUDBannerShown)
	{
		return;
	}

	bHUDBannerShown = false;

	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	if (UHorrorHUDWidget* HUD = PlayerController ? PlayerController->GetHUDWidget() : nullptr)
	{
		HUD->HideIncomingCall();
	}
}

void UHorrorPhoneCallComponent::ReportCallEvent(const FGameplayTag& EventTag) const
{
	FGameplayTagContainer ContextTags;
	if (CurrentContact && CurrentContact->ContactTag.IsValid())
	{
		ContextTags.AddTag(CurrentContact->ContactTag);
	}

	UQuestFunctionLibrary::ReportQuestEvent(this, EventTag, ContextTags, 1, GetOwner());
}

void UHorrorPhoneCallComponent::PlayCallSound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

// ---------- save

void UHorrorPhoneCallComponent::OnSaveDataLoaded_Implementation()
{
	ResetCall();
}

#undef LOCTEXT_NAMESPACE

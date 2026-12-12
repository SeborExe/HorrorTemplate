// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorConversationComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dialogue/DialogueComponent.h"
#include "Dialogue/DialogueFunctionLibrary.h"
#include "Dialogue/UI/DialogueMainWidget.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorDialogueWidget.h"
#include "HorrorGameFlow.h"
#include "HorrorMainPlayerController.h"
#include "HorrorPlayerPawn.h"
#include "HorrorSettings.h"
#include "HorrorTemplate.h"
#include "InteractionComponent.h"
#include "JournalComponent.h"
#include "MonologueComponent.h"

UHorrorConversationComponent::UHorrorConversationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

UHorrorConversationComponent* UHorrorConversationComponent::Get(const UObject* WorldContextObject)
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(UGameplayStatics::GetPlayerController(WorldContextObject, 0));
	return PlayerController ? PlayerController->GetConversation() : nullptr;
}

bool UHorrorConversationComponent::StartConversationWith(const UObject* WorldContextObject, UDialogueComponent* InSpeaker)
{
	UHorrorConversationComponent* Conversation = Get(WorldContextObject);
	return Conversation && Conversation->StartConversation(InSpeaker);
}

bool UHorrorConversationComponent::IsPlayerInConversation(const UObject* WorldContextObject)
{
	const UHorrorConversationComponent* Conversation = Get(WorldContextObject);
	return Conversation && Conversation->IsInConversation();
}

bool UHorrorConversationComponent::StartConversation(UDialogueComponent* InSpeaker, TSubclassOf<UHorrorDialogueWidget> WidgetClass)
{
	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (!PlayerController || !InSpeaker || IsInConversation() || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return false;
	}

	TSubclassOf<UHorrorDialogueWidget> UsedClass = WidgetClass;
	if (!UsedClass)
	{
		const UHorrorProjectSettings* Settings = UHorrorProjectSettings::Get();
		UsedClass = Settings ? Settings->DialogueWidgetClass.LoadSynchronous() : nullptr;
	}
	if (!UsedClass)
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Start Conversation: set the Dialogue Widget Class in Project Settings -> Game -> Horror Template."));
		return false;
	}

	// hands and head free: no inspected item, no journal, no monologue over the talk
	AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(PlayerController);
	if (const AHorrorPlayerPawn* PlayerPawn = Cast<AHorrorPlayerPawn>(PlayerController->GetPawn()))
	{
		if (UInteractionComponent* Interaction = PlayerPawn->GetInteraction())
		{
			// reading -> inspecting -> put back
			for (int32 Step = 0; Step < 2 && (Interaction->IsInspecting() || Interaction->IsReading()); ++Step)
			{
				Interaction->CancelInspect();
			}
		}
	}
	if (HorrorController)
	{
		if (UJournalComponent* Journal = HorrorController->GetJournal(); Journal && Journal->IsJournalOpen())
		{
			Journal->CloseJournal();
		}
		if (UMonologueComponent* Monologue = HorrorController->GetMonologue())
		{
			Monologue->StopMonologue();
		}
	}

	// held keys (sprint, zoom) get their release now - the widget takes the input
	PlayerController->FlushPressedKeys();

	bool bStarted = false;
	UDialogueMainWidget* NewWidget = UDialogueFunctionLibrary::BeginDialogue(PlayerController, InSpeaker, UsedClass, nullptr, bStarted);
	if (!bStarted)
	{
		return false;
	}

	Speaker = InSpeaker;
	Widget = Cast<UHorrorDialogueWidget>(NewWidget);

	// no prompt / outline on the speaker while talking
	if (const AHorrorPlayerPawn* PlayerPawn = Cast<AHorrorPlayerPawn>(PlayerController->GetPawn()))
	{
		if (UInteractionComponent* Interaction = PlayerPawn->GetInteraction())
		{
			Interaction->SetInteractionBlocked(true);
			BlockedInteraction = Interaction;
		}
	}
	InSpeaker->OnDialogueEnded.AddUniqueDynamic(this, &UHorrorConversationComponent::HandleDialogueEnded);

	// the pause menu gives the focus back to the dialogue when it closes
	if (HorrorController)
	{
		HorrorController->SetModalWidget(NewWidget);
	}

	SetComponentTickEnabled(true);
	OnConversationStarted.Broadcast(InSpeaker);
	return true;
}

void UHorrorConversationComponent::EndConversation()
{
	if (UDialogueComponent* CurrentSpeaker = Speaker.Get())
	{
		// broadcasts OnDialogueEnded -> the widget closes, HandleDialogueEnded cleans up
		CurrentSpeaker->EndDialogue();
	}

	if (Speaker.IsValid())
	{
		Finish();
	}
}

void UHorrorConversationComponent::HandleDialogueEnded()
{
	Finish();
}

void UHorrorConversationComponent::Finish()
{
	UDialogueComponent* OldSpeaker = Speaker.Get();
	if (OldSpeaker)
	{
		OldSpeaker->OnDialogueEnded.RemoveDynamic(this, &UHorrorConversationComponent::HandleDialogueEnded);
	}

	if (AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(GetOwner()))
	{
		HorrorController->SetModalWidget(nullptr);
	}

	if (UInteractionComponent* Interaction = BlockedInteraction.Get())
	{
		Interaction->SetInteractionBlocked(false);
	}
	BlockedInteraction.Reset();

	Speaker.Reset();
	Widget.Reset();
	SetComponentTickEnabled(false);

	OnConversationEnded.Broadcast(OldSpeaker);
}

void UHorrorConversationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDialogueComponent* CurrentSpeaker = Speaker.Get())
	{
		CurrentSpeaker->OnDialogueEnded.RemoveDynamic(this, &UHorrorConversationComponent::HandleDialogueEnded);
	}
	Speaker.Reset();

	Super::EndPlay(EndPlayReason);
}

bool UHorrorConversationComponent::GetSpeakerLookPoint(FVector& OutPoint) const
{
	const UDialogueComponent* CurrentSpeaker = Speaker.Get();
	const AActor* SpeakerActor = CurrentSpeaker ? CurrentSpeaker->GetOwner() : nullptr;
	if (!SpeakerActor)
	{
		return false;
	}

	if (!CurrentSpeaker->LookAtSocket.IsNone())
	{
		const USkeletalMeshComponent* Body = SpeakerActor->FindComponentByClass<USkeletalMeshComponent>();
		if (Body && Body->DoesSocketExist(CurrentSpeaker->LookAtSocket))
		{
			OutPoint = Body->GetSocketLocation(CurrentSpeaker->LookAtSocket);
			return true;
		}
	}

	// pawns: their eyes; other actors: their location
	FRotator Unused;
	SpeakerActor->GetActorEyesViewPoint(OutPoint, Unused);
	return true;
}

FVector2D UHorrorConversationComponent::GetCursorOffset() const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;

	if (!PlayerController || !PlayerController->GetMousePosition(MouseX, MouseY))
	{
		return FVector2D::ZeroVector;
	}

	PlayerController->GetViewportSize(ViewportWidth, ViewportHeight);
	if (ViewportWidth <= 0 || ViewportHeight <= 0)
	{
		return FVector2D::ZeroVector;
	}

	return FVector2D(
		FMath::Clamp(MouseX / ViewportWidth * 2.0f - 1.0f, -1.0f, 1.0f),
		FMath::Clamp(MouseY / ViewportHeight * 2.0f - 1.0f, -1.0f, 1.0f));
}

void UHorrorConversationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UDialogueComponent* CurrentSpeaker = Speaker.Get();
	if (!CurrentSpeaker)
	{
		Finish();
		return;
	}

	// caught mid-talk
	if (UHorrorGameFlowLibrary::IsGameOver(this))
	{
		EndConversation();
		return;
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	FVector LookPoint;
	if (!PlayerController || !CurrentSpeaker->bFaceSpeaker || !GetSpeakerLookPoint(LookPoint))
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector2D Cursor = GetCursorOffset();
	FRotator Desired = (LookPoint - ViewLocation).Rotation();
	Desired.Yaw += Cursor.X * LookAroundYaw;
	Desired.Pitch -= Cursor.Y * LookAroundPitch;
	Desired.Roll = 0.0f;

	const FRotator Current = PlayerController->GetControlRotation();
	PlayerController->SetControlRotation(FMath::RInterpTo(Current, Desired, DeltaTime, TurnSpeed));
}

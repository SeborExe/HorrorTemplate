// Copyright Epic Games, Inc. All Rights Reserved.

#include "WatchableComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "FearComponent.h"
#include "HorrorGameplayTags.h"
#include "QuestFunctionLibrary.h"
#include "WatchSubsystem.h"

UWatchableComponent::UWatchableComponent()
{
	// UWatchSubsystem updates it on a shared timer
	PrimaryComponentTick.bCanEverTick = false;
}

void UWatchableComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWatchSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UWatchSubsystem>() : nullptr)
	{
		Subsystem->Register(this);
	}
}

void UWatchableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWatchSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UWatchSubsystem>() : nullptr)
	{
		Subsystem->Unregister(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UWatchableComponent::SetWatchEnabled(bool bEnabled)
{
	bWatchEnabled = bEnabled;

	if (!bEnabled)
	{
		SetState(EWatchState::NotVisible);
	}
}

void UWatchableComponent::UpdateWatch(const APlayerController* PlayerController, float DeltaTime)
{
	EWatchState NewState = EWatchState::NotVisible;

	// keep the last known pawn, so "ended" events still say who it was
	if (APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr)
	{
		Viewer = Pawn;
	}

	const AActor* Owner = GetOwner();
	if (bWatchEnabled && PlayerController && Owner && (!bRequireRendered || UHorrorVisionLibrary::WasActorRendered(Owner)))
	{
		TArray<FVector> Points;
		UHorrorVisionLibrary::GatherActorWatchPoints(Owner, Points);
		NewState = UHorrorVisionLibrary::EvaluatePoints(PlayerController, Points, LookAngle, MaxDistance, Owner);
	}

	SetState(NewState);

	if (State != EWatchState::LookedAt)
	{
		return;
	}

	LookTime += DeltaTime;
	TotalLookTime += DeltaTime;

	AddFear(FearPerSecondLooked * DeltaTime);

	if (LookTimeThreshold > 0.0f && !bLookTimeReached && LookTime >= LookTimeThreshold)
	{
		bLookTimeReached = true;
		AddFear(FearOnLookTimeReached);
		OnLookTimeReached.Broadcast(Viewer.Get(), LookTime);
		ReportWatchEvent(HorrorTags::Event_Watch_LookedAt);
	}
}

void UWatchableComponent::SetState(EWatchState NewState)
{
	if (NewState == State)
	{
		return;
	}

	const EWatchState OldState = State;
	State = NewState;

	APawn* Player = Viewer.Get();

	const bool bWasSeen = OldState != EWatchState::NotVisible;
	const bool bIsSeen = NewState != EWatchState::NotVisible;
	const bool bWasLooked = OldState == EWatchState::LookedAt;
	const bool bIsLooked = NewState == EWatchState::LookedAt;

	// a look ends before "stopped seeing", and "seen" comes before a look starts
	if (bWasLooked && !bIsLooked)
	{
		const float EndedLookTime = LookTime;
		LookTime = 0.0f;
		OnLookEnded.Broadcast(Player, EndedLookTime);
	}

	if (bWasSeen && !bIsSeen)
	{
		OnStoppedSeeing.Broadcast(Player);
	}

	if (!bWasSeen && bIsSeen)
	{
		AddFear(FearOnSeen);
		OnSeen.Broadcast(Player);
		ReportWatchEvent(HorrorTags::Event_Watch_Seen);
	}

	if (!bWasLooked && bIsLooked)
	{
		LookTime = 0.0f;
		bLookTimeReached = false;
		AddFear(FearOnLookStarted);
		OnLookStarted.Broadcast(Player);

		// no threshold: a look is enough for the quest
		if (LookTimeThreshold <= 0.0f)
		{
			ReportWatchEvent(HorrorTags::Event_Watch_LookedAt);
		}
	}

	OnWatchStateChanged.Broadcast(Player, NewState, OldState);
}

void UWatchableComponent::AddFear(float Amount) const
{
	if (Amount <= 0.0f)
	{
		return;
	}

	if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
	{
		Fear->AddFear(Amount);
	}
}

void UWatchableComponent::ReportWatchEvent(const FGameplayTag& EventTag) const
{
	if (!WatchTag.IsValid())
	{
		return;
	}

	FQuestEvent Event(EventTag);
	Event.ContextTags.AddTag(WatchTag);
	UQuestFunctionLibrary::ReportEvent(this, Event);
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "WatchSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "WatchableComponent.h"

bool UWatchSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWatchSubsystem::Register(UWatchableComponent* Watchable)
{
	if (!Watchable)
	{
		return;
	}

	Watchables.AddUnique(Watchable);

	UWorld* World = GetWorld();
	if (World && !World->GetTimerManager().IsTimerActive(UpdateTimer))
	{
		LastUpdateTime = World->GetTimeSeconds();
		World->GetTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateWatchables, UpdateInterval, true);
	}
}

void UWatchSubsystem::Unregister(UWatchableComponent* Watchable)
{
	Watchables.Remove(Watchable);
}

void UWatchSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}

	Watchables.Reset();

	Super::Deinitialize();
}

void UWatchSubsystem::UpdateWatchables()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// real time since the last check (timers can fire late); capped so a hitch doesn't count as a long look
	const double Now = World->GetTimeSeconds();
	const float DeltaTime = FMath::Clamp(static_cast<float>(Now - LastUpdateTime), 0.0f, 0.5f);
	LastUpdateTime = Now;

	Watchables.RemoveAll([](const TWeakObjectPtr<UWatchableComponent>& Watchable) { return !Watchable.IsValid(); });

	if (Watchables.IsEmpty())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
		return;
	}

	// single player: the first local player is the viewer
	const APlayerController* PlayerController = World->GetFirstPlayerController();

	// copy: events may destroy actors or register / unregister components
	const TArray<TWeakObjectPtr<UWatchableComponent>> Snapshot = Watchables;
	for (const TWeakObjectPtr<UWatchableComponent>& Watchable : Snapshot)
	{
		if (UWatchableComponent* Component = Watchable.Get())
		{
			Component->UpdateWatch(PlayerController, DeltaTime);
		}
	}
}

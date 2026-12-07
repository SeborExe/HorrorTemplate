// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorQuestManagerComponent.h"
#include "GameFramework/Actor.h"
#include "SaveKitSubsystem.h"

void UHorrorQuestManagerComponent::BeginPlay()
{
	// decided before Super::BeginPlay, which schedules the first evaluation for the next tick
	const AActor* OwnerActor = GetOwner();
	USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this);

	if (SaveKit && SaveKit->IsRestoring() && OwnerActor && OwnerActor->HasAuthority())
	{
		bEvaluateOnBeginPlay = false;
		bWaitingForRestore = true;
		SaveKit->OnRestoreFinished.AddDynamic(this, &UHorrorQuestManagerComponent::HandleRestoreFinished);
	}

	Super::BeginPlay();
}

void UHorrorQuestManagerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromSaveKit();

	Super::EndPlay(EndPlayReason);
}

void UHorrorQuestManagerComponent::SerializeCustomData(FArchive& Ar, int32 DataVersion)
{
	// writes on save; on load replaces the whole state and re-evaluates the quests
	SerializeQuestState(Ar);

	if (Ar.IsLoading() && !Ar.IsError())
	{
		bLoadedFromSave = true;
	}
}

void UHorrorQuestManagerComponent::HandleRestoreFinished(bool bFullWorld)
{
	// a streamed level finishing its restore isn't the end of the world restore
	if (!bFullWorld)
	{
		return;
	}

	UnbindFromSaveKit();

	if (bWaitingForRestore)
	{
		bWaitingForRestore = false;

		// the save had no quest state for us (new game, or saved before the quest log existed)
		if (!bLoadedFromSave)
		{
			RefreshQuests();
		}
	}
}

void UHorrorQuestManagerComponent::UnbindFromSaveKit()
{
	if (USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this))
	{
		SaveKit->OnRestoreFinished.RemoveDynamic(this, &UHorrorQuestManagerComponent::HandleRestoreFinished);
	}
}

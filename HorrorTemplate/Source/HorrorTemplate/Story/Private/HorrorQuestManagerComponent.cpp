// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorQuestManagerComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "SaveKitSubsystem.h"
#include "HorrorTemplate.h"
#include "MonologueComponent.h"

namespace HorrorQuestSavePrivate
{
	/** Retries while SaveKit can't save (another save in flight, a blocker): 20 x 0.5 s */
	static constexpr int32 MaxSaveRetries = 20;
	static constexpr float SaveRetryInterval = 0.5f;
}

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

	// the quest log only changes on the server, so only the server saves for it
	if (OwnerActor && OwnerActor->HasAuthority())
	{
		OnSaveRequested.AddDynamic(this, &UHorrorQuestManagerComponent::HandleSaveRequested);
	}

	// quest moments: the monologues and OnQuestMoment (phone conversations)
	OnQuestStarted.AddDynamic(this, &UHorrorQuestManagerComponent::HandleQuestStartedForMonologue);
	OnQuestStepChanged.AddDynamic(this, &UHorrorQuestManagerComponent::HandleStepChangedForMonologue);
	OnQuestCompleted.AddDynamic(this, &UHorrorQuestManagerComponent::HandleQuestCompletedForMonologue);
	OnQuestFailed.AddDynamic(this, &UHorrorQuestManagerComponent::HandleQuestFailedForMonologue);

	Super::BeginPlay();
}

void UHorrorQuestManagerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromSaveKit();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SaveRetryTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UHorrorQuestManagerComponent::SerializeCustomData(FArchive& Ar, int32 DataVersion)
{
	// the load's re-evaluation isn't a story moment: no quest monologues until the next tick
	if (Ar.IsLoading())
	{
		bMuteMonologues = true;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { bMuteMonologues = false; }));
		}
	}

	// writes on save; on load replaces the whole state and re-evaluates the quests
	SerializeQuestState(Ar);

	if (Ar.IsLoading() && !Ar.IsError())
	{
		bLoadedFromSave = true;
	}
}

void UHorrorQuestManagerComponent::HandleQuestStartedForMonologue(FGameplayTag QuestTag)
{
	PlayQuestMonologues(EQuestMonologueMoment::QuestStarted, QuestTag, FGameplayTag());
}

void UHorrorQuestManagerComponent::HandleStepChangedForMonologue(FGameplayTag QuestTag, FGameplayTag StepTag)
{
	PlayQuestMonologues(EQuestMonologueMoment::StepEntered, QuestTag, StepTag);
}

void UHorrorQuestManagerComponent::HandleQuestCompletedForMonologue(FGameplayTag QuestTag)
{
	PlayQuestMonologues(EQuestMonologueMoment::QuestCompleted, QuestTag, FGameplayTag());
}

void UHorrorQuestManagerComponent::HandleQuestFailedForMonologue(FGameplayTag QuestTag)
{
	PlayQuestMonologues(EQuestMonologueMoment::QuestFailed, QuestTag, FGameplayTag());
}

void UHorrorQuestManagerComponent::PlayQuestMonologues(EQuestMonologueMoment Moment, const FGameplayTag& QuestTag, const FGameplayTag& StepTag)
{
	if (bMuteMonologues || bWaitingForRestore)
	{
		return;
	}

	OnQuestMoment.Broadcast(Moment, QuestTag, StepTag);

	const AActor* OwnerActor = GetOwner();
	UMonologueComponent* Monologue = OwnerActor ? OwnerActor->FindComponentByClass<UMonologueComponent>() : nullptr;
	if (!Monologue)
	{
		return;
	}

	for (const FQuestMonologue& Entry : QuestMonologues)
	{
		if (Entry.Moment != Moment || !Entry.Monologue.IsSet() || !QuestTag.MatchesTagExact(Entry.QuestTag))
		{
			continue;
		}

		if (Moment == EQuestMonologueMoment::StepEntered && !StepTag.MatchesTagExact(Entry.StepTag))
		{
			continue;
		}

		Monologue->PlayComment(Entry.Monologue, Entry.Mode);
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

void UHorrorQuestManagerComponent::HandleSaveRequested(FGameplayTag QuestTag, FGameplayTag StepTag)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UE_LOG(LogHorrorTemplate, Log, TEXT("Quest %s: step %s finished with autosave."), *QuestTag.ToString(), *StepTag.ToString());

	// a newer request replaces a pending retry - it saves the newer state anyway
	World->GetTimerManager().ClearTimer(SaveRetryTimer);
	SaveRetriesLeft = HorrorQuestSavePrivate::MaxSaveRetries;

	// next frame: the event that finished the step (a pickup, a door) completes its own work first
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UHorrorQuestManagerComponent::TrySave));
}

void UHorrorQuestManagerComponent::TrySave()
{
	USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this);
	if (!SaveKit || !SaveKit->HasActiveSession())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Quest autosave skipped: no active save session."));
		return;
	}

	// a step finished while a save is being applied: that state comes from the save, nothing new to store
	if (bWaitingForRestore || SaveKit->IsLoading())
	{
		return;
	}

	if (!SaveKit->CanSaveNow())
	{
		if (SaveRetriesLeft-- > 0)
		{
			GetWorld()->GetTimerManager().SetTimer(SaveRetryTimer, this, &UHorrorQuestManagerComponent::TrySave, HorrorQuestSavePrivate::SaveRetryInterval, false);
		}
		else
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Quest autosave dropped: SaveKit could not save for %.0f s."),
				HorrorQuestSavePrivate::MaxSaveRetries * HorrorQuestSavePrivate::SaveRetryInterval);
		}
		return;
	}

	const bool bStarted = bStepSavesUseAutosaveSlots ? SaveKit->AutoSave() : SaveKit->SaveGame(FString());
	if (!bStarted)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Quest autosave did not start (autosave disabled in SaveKit?)."));
	}
}

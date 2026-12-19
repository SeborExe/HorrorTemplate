// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorEventTrigger.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "FearComponent.h"
#include "HorrorCameraLibrary.h"
#include "HorrorGameplayTags.h"
#include "HorrorVisionLibrary.h"
#include "MonologueComponent.h"
#include "HorrorMessagesComponent.h"
#include "HorrorPhoneCallComponent.h"
#include "Dialogue/DialogueAsset.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "SaveKitSubsystem.h"
#include "Dialogue/DialogueAction.h"

AHorrorEventTrigger::AHorrorEventTrigger()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	Trigger->SetCollisionProfileName(TEXT("Trigger"));
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->ShapeColor = FColor(255, 200, 40);

	FocusPoint = CreateDefaultSubobject<USceneComponent>(TEXT("FocusPoint"));
	FocusPoint->SetupAttachment(Root);
	FocusPoint->SetRelativeLocation(FVector(400.0f, 0.0f, 150.0f));
}

void AHorrorEventTrigger::BeginPlay()
{
	Super::BeginPlay();

	if (bTriggerOnOverlap)
	{
		Trigger->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::HandleTriggerOverlap);
	}

	ApplyRestingState();
	UpdateStoryTagWatch();

	// the save came in before BeginPlay, from a game saved while the reactions waited for Trigger Delay
	if (bReactionsPending && !GetWorldTimerManager().IsTimerActive(DelayTimer))
	{
		PendingInstigator = UGameplayStatics::GetPlayerPawn(this, 0);
		ScheduleReactions();
	}
}

void AHorrorEventTrigger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);

	Super::EndPlay(EndPlayReason);
}

bool AHorrorEventTrigger::CanTrigger() const
{
	if (bTriggerOnce && bHasFired)
	{
		return false;
	}

	// repeatable: wait out the cooldown (also covers the TriggerDelay of the last firing)
	if (!bTriggerOnce && LastFireTime >= 0.0)
	{
		const UWorld* World = GetWorld();
		if (World && World->GetTimeSeconds() - LastFireTime < FMath::Max(RetriggerCooldown, TriggerDelay))
		{
			return false;
		}
	}

	return AreStoryTagsMet();
}

bool AHorrorEventTrigger::AreStoryTagsMet() const
{
	if (RequiredStoryTags.IsEmpty() && BlockedByStoryTags.IsEmpty())
	{
		return true;
	}

	// story flags live in the quest log; without one, an event with requirements stays off
	const UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this);
	if (!QuestLog)
	{
		return false;
	}

	return QuestLog->HasAllGrantedTags(RequiredStoryTags) && !QuestLog->HasAnyGrantedTags(BlockedByStoryTags);
}

void AHorrorEventTrigger::TriggerEvent(AActor* InstigatorActor)
{
	TryTrigger(InstigatorActor, false);
}

void AHorrorEventTrigger::TryTrigger(AActor* InstigatorActor, bool bFromOverlap)
{
	if (!CanTrigger())
	{
		return;
	}

	if (IsWatchRuleMet())
	{
		CancelPendingEvent();
		FireEvent(InstigatorActor);
		return;
	}

	// wait for the gaze; a Blueprint call keeps waiting even if an overlap also armed it
	bPendingFromOverlap = bPending ? (bPendingFromOverlap && bFromOverlap) : bFromOverlap;
	bPending = true;
	PendingInstigator = InstigatorActor;

	if (!GetWorldTimerManager().IsTimerActive(PendingTimer))
	{
		GetWorldTimerManager().SetTimer(PendingTimer, this, &ThisClass::CheckPending, 0.1f, true);
	}
}

void AHorrorEventTrigger::CheckPending()
{
	if (!bPending)
	{
		CancelPendingEvent();
		return;
	}

	// started by walking in: give up once the player walked out
	if (bPendingFromOverlap)
	{
		const AActor* Player = PendingInstigator.Get();
		if (!Player || !Trigger->IsOverlappingActor(Player))
		{
			CancelPendingEvent();
			return;
		}
	}

	if (bTriggerOnce && bHasFired)
	{
		CancelPendingEvent();
		return;
	}

	if (CanTrigger() && IsWatchRuleMet())
	{
		AActor* InstigatorActor = PendingInstigator.Get();
		CancelPendingEvent();
		FireEvent(InstigatorActor);
	}
}

void AHorrorEventTrigger::CancelPendingEvent()
{
	bPending = false;
	bPendingFromOverlap = false;
	GetWorldTimerManager().ClearTimer(PendingTimer);
}

bool AHorrorEventTrigger::IsWatchRuleMet() const
{
	if (WatchRule == EJumpscareWatchRule::Always)
	{
		return true;
	}

	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!PlayerController)
	{
		return WatchRule == EJumpscareWatchRule::WhenNotSeen;
	}

	// FocusPoint, plus the actor's own meshes if a subclass adds any
	TArray<FVector> Points;
	UHorrorVisionLibrary::GatherActorWatchPoints(this, Points);
	Points.Add(FocusPoint->GetComponentLocation());

	const EWatchState State = UHorrorVisionLibrary::EvaluatePoints(PlayerController, Points, WatchLookAngle, 0.0f, this);

	return WatchRule == EJumpscareWatchRule::WhenNotSeen
		? State == EWatchState::NotVisible
		: State == EWatchState::LookedAt;
}

void AHorrorEventTrigger::FireEvent(AActor* InstigatorActor)
{
	bHasFired = true;
	LastFireTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	PendingInstigator = InstigatorActor;

	if (bTriggerOnce)
	{
		Trigger->SetGenerateOverlapEvents(false);
	}

	UpdateStoryTagWatch();
	ScheduleReactions();
}

void AHorrorEventTrigger::ScheduleReactions()
{
	// saved with the trigger: a save made during the delay still gets the reactions after the load
	bReactionsPending = true;

	if (TriggerDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(DelayTimer, this, &ThisClass::RunReactions, TriggerDelay, false);
	}
	else
	{
		RunReactions();
	}
}

void AHorrorEventTrigger::RunReactions()
{
	bReactionsPending = false;

	AActor* InstigatorActor = PendingInstigator.Get();
	const FVector FocusLocation = FocusPoint->GetComponentLocation();

	if (!StoryTagsToGrant.IsEmpty() || !StoryTagsToRemove.IsEmpty())
	{
		if (UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this))
		{
			QuestLog->GrantTags(StoryTagsToGrant);
			QuestLog->RemoveTags(StoryTagsToRemove);
		}
	}

	if (Sound)
	{
		if (bSoundAtFocusPoint)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, FocusLocation, SoundVolume);
		}
		else
		{
			// not a UI sound: it should pause with the game
			UGameplayStatics::PlaySound2D(this, Sound, SoundVolume, 1.0f, 0.0f, nullptr, this, /*bIsUISound*/ false);
		}
	}

	if (CameraShake)
	{
		UHorrorCameraLibrary::PlayCameraShake(this, CameraShake, ShakeScale);
	}

	if (FearAmount > 0.0f)
	{
		if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
		{
			Fear->AddFear(FearAmount);
		}
	}

	if (bForceLook)
	{
		UHorrorCameraLibrary::ForceLookAtComponent(this, FocusPoint, NAME_None, LookTurnTime, LookHoldTime, bLockMovement);
	}

	if (Monologue.IsSet())
	{
		UHorrorMonologueLibrary::PlayComment(this, Monologue, MonologueMode);
	}

	if (PhoneContact && PhoneConversation)
	{
		if (UHorrorMessagesComponent* PlayerMessages = UHorrorMessagesComponent::Get(this))
		{
			PlayerMessages->StartPhoneConversation(PhoneContact, PhoneConversation, bPhoneConversationRestarts);
		}
	}

	if (PhoneCallContact && PhoneCallConversation)
	{
		if (UHorrorPhoneCallComponent* PlayerCalls = UHorrorPhoneCallComponent::Get(this))
		{
			PlayerCalls->StartPhoneCall(PhoneCallContact, PhoneCallConversation, PhoneCallRingTime, bPhoneCallCanDecline);
		}
	}

	for (AJumpscareActor* Jumpscare : Jumpscares)
	{
		if (IsValid(Jumpscare))
		{
			Jumpscare->TriggerJumpscare(InstigatorActor);
		}
	}

	if (!Actions.IsEmpty())
	{
		APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
		for (UDialogueAction* StoryAction : Actions)
		{
			if (StoryAction)
			{
				StoryAction->Run(PlayerController, this, GetWorld());
			}
		}
	}

	BP_OnEventTriggered(InstigatorActor);
	OnTriggered.Broadcast(InstigatorActor);

	FQuestEvent Event(HorrorTags::Event_Trigger_Fired);
	if (TriggerTag.IsValid())
	{
		Event.ContextTags.AddTag(TriggerTag);
	}
	Event.Instigator = InstigatorActor;
	UQuestFunctionLibrary::ReportEvent(this, Event);

	PendingInstigator.Reset();
}

void AHorrorEventTrigger::ResetEvent()
{
	GetWorldTimerManager().ClearTimer(DelayTimer);
	CancelPendingEvent();

	bHasFired = false;
	bReactionsPending = false;
	bStoryTagsWereMet = false;
	LastFireTime = -1.0;
	PendingInstigator.Reset();

	ApplyRestingState();
	UpdateStoryTagWatch();
}

void AHorrorEventTrigger::OnSaveDataLoaded_Implementation()
{
	// may come before or after BeginPlay; both end in the same state
	ApplyRestingState();
	UpdateStoryTagWatch();

	// saved while waiting for Trigger Delay: the reactions never ran in that game
	if (bReactionsPending && HasActorBegunPlay() && !GetWorldTimerManager().IsTimerActive(DelayTimer))
	{
		PendingInstigator = UGameplayStatics::GetPlayerPawn(this, 0);
		ScheduleReactions();
	}
}

void AHorrorEventTrigger::UpdateStoryTagWatch()
{
	if (!GetWorld())
	{
		return;
	}

	const bool bWatch = bTriggerOnStoryTags && !(bTriggerOnce && bHasFired);
	FTimerManager& Timers = GetWorldTimerManager();

	if (!bWatch)
	{
		Timers.ClearTimer(StoryTagTimer);
	}
	else if (!Timers.IsTimerActive(StoryTagTimer))
	{
		// the first look a moment after the start, once the controller's quest log and a loading save are in place
		Timers.SetTimer(StoryTagTimer, this, &ThisClass::CheckStoryTags, 0.25f, true, 0.5f);
	}
}

void AHorrorEventTrigger::CheckStoryTags()
{
	if (!bTriggerOnStoryTags || (bTriggerOnce && bHasFired))
	{
		UpdateStoryTagWatch();
		return;
	}

	// the save decides first whether it already fired
	if (const USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this))
	{
		if (SaveKit->IsLoading())
		{
			return;
		}
	}

	// only the moment the tags become met counts (a repeatable trigger doesn't fire again every cooldown);
	// requirements without a quest log can't be checked yet and count as not met
	const bool bMet = AreStoryTagsMet();
	const bool bBecameMet = bMet && !bStoryTagsWereMet;
	bStoryTagsWereMet = bMet;

	if (bBecameMet && !bPending)
	{
		TryTrigger(UGameplayStatics::GetPlayerPawn(this, 0), false);
	}
}

void AHorrorEventTrigger::ApplyRestingState()
{
	if (Trigger)
	{
		Trigger->SetGenerateOverlapEvents(bTriggerOnOverlap && !(bTriggerOnce && bHasFired));
	}
}

void AHorrorEventTrigger::HandleTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}

	TryTrigger(OtherActor, true);
}

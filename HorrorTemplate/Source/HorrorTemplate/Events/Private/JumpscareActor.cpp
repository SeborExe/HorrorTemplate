// Copyright Epic Games, Inc. All Rights Reserved.

#include "JumpscareActor.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HorrorCameraLibrary.h"
#include "HorrorCameraShakes.h"
#include "HorrorGameplayTags.h"
#include "HorrorSettings.h"
#include "FearComponent.h"
#include "HorrorVisionLibrary.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"

AJumpscareActor::AJumpscareActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetBoxExtent(FVector(150.0f, 150.0f, 100.0f));
	Trigger->SetCollisionProfileName(TEXT("Trigger"));
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->ShapeColor = FColor(255, 40, 40);

	LookTarget = CreateDefaultSubobject<USceneComponent>(TEXT("LookTarget"));
	LookTarget->SetupAttachment(Root);
	LookTarget->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));

	CameraShake = UHorrorShake_Impact::StaticClass();
}

void AJumpscareActor::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(Sound, &UHorrorProjectSettings::JumpscareSound);

	if (bTriggerOnOverlap)
	{
		Trigger->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::HandleTriggerOverlap);
	}

	ApplyRestingState();
}

void AJumpscareActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);

	Super::EndPlay(EndPlayReason);
}

bool AJumpscareActor::CanTrigger() const
{
	if (bRunning || (bTriggerOnce && bHasTriggered))
	{
		return false;
	}

	if (RequiredStoryTags.IsEmpty() && BlockedByStoryTags.IsEmpty())
	{
		return true;
	}

	// story flags live in the quest log; without one, a scare with requirements stays off
	const UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this);
	if (!QuestLog)
	{
		return false;
	}

	return QuestLog->HasAllGrantedTags(RequiredStoryTags) && !QuestLog->HasAnyGrantedTags(BlockedByStoryTags);
}

void AJumpscareActor::TriggerJumpscare(AActor* InstigatorActor)
{
	TryTrigger(InstigatorActor, false);
}

void AJumpscareActor::TryTrigger(AActor* InstigatorActor, bool bFromOverlap)
{
	if (!CanTrigger())
	{
		return;
	}

	if (IsWatchRuleMet())
	{
		CancelPendingJumpscare();
		FireJumpscare(InstigatorActor);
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

void AJumpscareActor::CheckPending()
{
	if (!bPending)
	{
		CancelPendingJumpscare();
		return;
	}

	// started by walking in: give up once the player walked out
	if (bPendingFromOverlap)
	{
		const AActor* Player = PendingInstigator.Get();
		if (!Player || !Trigger->IsOverlappingActor(Player))
		{
			CancelPendingJumpscare();
			return;
		}
	}

	// used up meanwhile (e.g. reset / loaded) - stop; story tags not met yet - keep waiting
	if (bTriggerOnce && bHasTriggered)
	{
		CancelPendingJumpscare();
		return;
	}

	if (CanTrigger() && IsWatchRuleMet())
	{
		AActor* InstigatorActor = PendingInstigator.Get();
		CancelPendingJumpscare();
		FireJumpscare(InstigatorActor);
	}
}

void AJumpscareActor::CancelPendingJumpscare()
{
	bPending = false;
	bPendingFromOverlap = false;
	GetWorldTimerManager().ClearTimer(PendingTimer);
}

bool AJumpscareActor::IsWatchRuleMet() const
{
	if (WatchRule == EJumpscareWatchRule::Always)
	{
		return true;
	}

	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!PlayerController)
	{
		// nobody to see it
		return WatchRule == EJumpscareWatchRule::WhenNotSeen;
	}

	// the spot itself and the (possibly hidden) meshes that will appear
	TArray<FVector> Points;
	UHorrorVisionLibrary::GatherActorWatchPoints(this, Points);
	Points.Add(LookTarget->GetComponentLocation());

	const EWatchState State = UHorrorVisionLibrary::EvaluatePoints(PlayerController, Points, WatchLookAngle, 0.0f, this);

	return WatchRule == EJumpscareWatchRule::WhenNotSeen
		? State == EWatchState::NotVisible
		: State == EWatchState::LookedAt;
}

void AJumpscareActor::FireJumpscare(AActor* InstigatorActor)
{
	bRunning = true;
	bHasTriggered = true;
	PendingInstigator = InstigatorActor;

	if (bTriggerOnce)
	{
		SetTriggerEnabled(false);
	}

	if (TriggerDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(DelayTimer, this, &ThisClass::StartJumpscare, TriggerDelay, false);
	}
	else
	{
		StartJumpscare();
	}
}

void AJumpscareActor::StartJumpscare()
{
	AActor* InstigatorActor = PendingInstigator.Get();

	if (bHiddenOutsideScare)
	{
		SetActorHiddenInGame(false);
	}

	if (Sound)
	{
		if (bSoundIn3D)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, LookTarget->GetComponentLocation(), SoundVolume);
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

	if (bForceLook)
	{
		UHorrorCameraLibrary::ForceLookAtComponent(this, LookTarget, NAME_None, LookTurnTime, LookHoldTime, bLockMovement);
	}

	if (FearAmount > 0.0f)
	{
		if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
		{
			Fear->AddFear(FearAmount);
		}
	}

	BP_OnJumpscareStarted(InstigatorActor);

	FQuestEvent Event(HorrorTags::Event_Scare_Triggered);
	if (ScareTag.IsValid())
	{
		Event.ContextTags.AddTag(ScareTag);
	}
	Event.Instigator = InstigatorActor;
	UQuestFunctionLibrary::ReportEvent(this, Event);

	if (VisibleTime > 0.0f)
	{
		GetWorldTimerManager().SetTimer(VisibleTimer, this, &ThisClass::EndJumpscare, VisibleTime, false);
	}
	else
	{
		// stays visible; the scare is over as far as re-triggering goes
		bRunning = false;
	}
}

void AJumpscareActor::EndJumpscare()
{
	if (bHiddenOutsideScare)
	{
		SetActorHiddenInGame(true);
	}

	bRunning = false;
	PendingInstigator.Reset();

	BP_OnJumpscareEnded();
}

void AJumpscareActor::ResetJumpscare()
{
	GetWorldTimerManager().ClearTimer(DelayTimer);
	GetWorldTimerManager().ClearTimer(VisibleTimer);
	CancelPendingJumpscare();

	bHasTriggered = false;
	bRunning = false;
	PendingInstigator.Reset();

	ApplyRestingState();
}

void AJumpscareActor::OnSaveDataLoaded_Implementation()
{
	// may come before or after BeginPlay; both end in the same state
	ApplyRestingState();
}

void AJumpscareActor::ApplyRestingState()
{
	// a used-up once-only scare doesn't listen any more
	SetTriggerEnabled(bTriggerOnOverlap && !(bTriggerOnce && bHasTriggered));

	// hidden outside the scare - except one that fired and was meant to stay (VisibleTime <= 0)
	if (bHiddenOutsideScare)
	{
		const bool bStaysVisible = bHasTriggered && VisibleTime <= 0.0f;
		SetActorHiddenInGame(!bStaysVisible);
	}
}

void AJumpscareActor::HandleTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled())
	{
		return;
	}

	TryTrigger(OtherActor, true);
}

void AJumpscareActor::SetTriggerEnabled(bool bEnabled)
{
	if (Trigger)
	{
		Trigger->SetGenerateOverlapEvents(bEnabled);
	}
}

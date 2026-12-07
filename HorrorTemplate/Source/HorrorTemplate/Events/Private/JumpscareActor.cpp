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
#include "FearComponent.h"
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
	if (!CanTrigger())
	{
		return;
	}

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

	TriggerJumpscare(OtherActor);
}

void AJumpscareActor::SetTriggerEnabled(bool bEnabled)
{
	if (Trigger)
	{
		Trigger->SetGenerateOverlapEvents(bEnabled);
	}
}

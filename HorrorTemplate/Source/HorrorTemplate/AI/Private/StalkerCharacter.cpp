// Copyright Epic Games, Inc. All Rights Reserved.

#include "StalkerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorCameraShakes.h"
#include "StalkerAIController.h"

#define LOCTEXT_NAMESPACE "StalkerCharacter"

namespace StalkerCharacterPrivate
{
	/** The controller, spawning it if the stalker isn't possessed yet (a command right after spawning) */
	static AStalkerAIController* EnsureController(AStalkerCharacter* Stalker)
	{
		if (!Stalker)
		{
			return nullptr;
		}

		if (!Stalker->GetController())
		{
			Stalker->SpawnDefaultController();
		}

		return Stalker->GetStalkerController();
	}
}

AStalkerCharacter::AStalkerCharacter()
{
	AIControllerClass = AStalkerAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// the controller's focus turns the body (walking: along the path; standing: where it looks)
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = true;
		Movement->RotationRate = FRotator(0.0f, 300.0f, 0.0f);
		Movement->MaxWalkSpeed = WalkSpeed;
	}

	// eyes about 160 cm above the floor (capsule half height 88)
	BaseEyeHeight = 72.0f;

	// UE5 mannequin: feet on the capsule's bottom, facing X
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		Body->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -88.0f), FRotator(0.0f, -90.0f, 0.0f));
	}

	JumpscareShake = UHorrorShake_Impact::StaticClass();
	GameOverText = LOCTEXT("GameOver", "You were caught");
}

// ---------- commands

void AStalkerCharacter::Activate()
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->Activate();
	}
}

void AStalkerCharacter::Deactivate(bool bHide)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->Deactivate(bHide);
	}
}

void AStalkerCharacter::AppearAt(FVector Location, FRotator Rotation, bool bActivate)
{
	TeleportTo(Location, FRotator(0.0f, Rotation.Yaw, 0.0f), false, true);

	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->SetControlRotation(FRotator(0.0f, Rotation.Yaw, 0.0f));
		AI->AppearAt(bActivate);
	}
}

void AStalkerCharacter::FollowRoute(AStalkerRoute* Route, bool bStartAtNearest)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->FollowRoute(Route, bStartAtNearest);
	}
}

void AStalkerCharacter::GoTo(FVector Location, EStalkerPace Pace, bool bIgnorePlayer)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->GoTo(Location, Pace, bIgnorePlayer);
	}
}

void AStalkerCharacter::Investigate(FVector Location)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->Investigate(Location, 1.0f, nullptr);
	}
}

void AStalkerCharacter::SearchArea(FVector Center, float Radius, float Duration)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->SearchArea(Center, Radius, Duration, EStalkerPace::Walk);
	}
}

void AStalkerCharacter::CheckHidingSpot(AHidingSpot* Spot, bool bKnowsPlayerInside)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->CheckHidingSpot(Spot, bKnowsPlayerInside);
	}
}

void AStalkerCharacter::StartChase()
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->StartChase();
	}
}

void AStalkerCharacter::LeaveTo(FVector Location, bool bHideOnArrival)
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->LeaveTo(Location, bHideOnArrival);
	}
}

void AStalkerCharacter::StandStill()
{
	if (AStalkerAIController* AI = StalkerCharacterPrivate::EnsureController(this))
	{
		AI->StandStill();
	}
}

// ---------- queries

AStalkerAIController* AStalkerCharacter::GetStalkerController() const
{
	return Cast<AStalkerAIController>(GetController());
}

EStalkerState AStalkerCharacter::GetStalkerState() const
{
	const AStalkerAIController* AI = GetStalkerController();
	return AI ? AI->GetStalkerState() : EStalkerState::Dormant;
}

bool AStalkerCharacter::CanSeePlayer() const
{
	const AStalkerAIController* AI = GetStalkerController();
	return AI && AI->CanSeePlayer();
}

float AStalkerCharacter::GetAwareness() const
{
	const AStalkerAIController* AI = GetStalkerController();
	return AI ? AI->GetAwareness() : 0.0f;
}

// ---------- notifications from the controller

void AStalkerCharacter::NotifyStateChanged(EStalkerState NewState, EStalkerState OldState)
{
	if (NewState == EStalkerState::Chase && ChaseStartSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ChaseStartSound, GetPawnViewLocation());
	}

	BP_OnStateChanged(NewState, OldState);
	OnStateChanged.Broadcast(NewState, OldState);

	if (NewState == EStalkerState::Chase)
	{
		OnPlayerSpotted.Broadcast();
	}
}

void AStalkerCharacter::NotifyInspecting(AHidingSpot* Spot, bool bStarted)
{
	BP_OnInspecting(Spot, bStarted);
}

void AStalkerCharacter::NotifySpotChecked(AHidingSpot* Spot, bool bFound)
{
	OnHidingSpotChecked.Broadcast(Spot, bFound);
}

void AStalkerCharacter::NotifyCaughtPlayer(bool bPlayerWasHidden)
{
	BP_OnCaughtPlayer(bPlayerWasHidden);
	OnCaughtPlayer.Broadcast();
}

void AStalkerCharacter::NotifyDoorBlocked(ADoorActor* Door)
{
	BP_OnDoorBlocked(Door);
}

void AStalkerCharacter::NotifyNoiseHeard(FVector Location, float Loudness, FName Tag)
{
	BP_OnNoiseHeard(Location, Loudness, Tag);
}

void AStalkerCharacter::NotifyNoticedLight(FVector Location)
{
	BP_OnNoticedLight(Location);
}

void AStalkerCharacter::SetPresent(bool bPresent)
{
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bPresent)
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
		else
		{
			// no collision: it would fall through the floor
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
	}
}

#undef LOCTEXT_NAMESPACE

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
	/** The values an intelligence preset sets */
	struct FIntelligencePreset
	{
		// sight
		float SightRange;
		float SightHalfAngle;
		float MinNoticeTime;
		float MaxNoticeTime;
		float CrouchSightScale;
		float InvestigateAwareness;
		float AwarenessDecay;
		float DarkVisibility;
		float BeamNoticeScale;
		bool bNoticesLightSpots;
		float LightSpotNoticeTime;
		// hearing
		float HearingRange;
		float WallHearingScale;
		// search
		float SearchRadius;
		float SearchTime;
		float InvestigateSearchTime;
		float HidingSpotCheckChance;
		float HeardHidingCheckChance;
		// hiding spots
		float WitnessTime;
		float FindChance;
		float FindChanceHoldingBreath;
	};

	/** Super Stupid, Stupid, Normal (= the C++ defaults), Smart, Genius */
	static const FIntelligencePreset IntelligencePresets[] =
	{
		//  sight  angle  minN  maxN  crouch invest decay  dark  beam  spots  spotT   hear  wall   radius  search invS  spotCh heardCh  witn  find  findBr
		{   900.f, 35.f, 1.0f, 4.0f, 0.40f, 0.60f, 0.60f, 0.15f, 0.60f, false, 1.5f,   900.f, 0.25f,  400.f,  6.f,  0.f, 0.00f, 0.20f,  0.0f, 0.30f, 0.05f },
		{  1200.f, 45.f, 0.7f, 3.0f, 0.50f, 0.50f, 0.40f, 0.20f, 0.50f, false, 1.2f,  1300.f, 0.35f,  600.f, 12.f,  4.f, 0.15f, 0.45f,  0.5f, 0.50f, 0.10f },
		{  1600.f, 55.f, 0.4f, 2.2f, 0.60f, 0.40f, 0.25f, 0.30f, 0.35f, true,  0.8f,  1800.f, 0.50f,  800.f, 20.f,  8.f, 0.35f, 0.75f,  1.0f, 0.70f, 0.20f },
		{  2000.f, 65.f, 0.3f, 1.6f, 0.70f, 0.30f, 0.15f, 0.40f, 0.25f, true,  0.5f,  2300.f, 0.60f, 1000.f, 30.f, 12.f, 0.50f, 0.90f,  2.0f, 0.85f, 0.35f },
		{  2500.f, 75.f, 0.2f, 1.2f, 0.80f, 0.20f, 0.08f, 0.50f, 0.15f, true,  0.3f,  2800.f, 0.70f, 1300.f, 45.f, 18.f, 0.70f, 1.00f,  3.5f, 0.95f, 0.50f },
	};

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

void AStalkerCharacter::BeginPlay()
{
	// the preset wins over values changed by hand while it was picked
	ApplyIntelligencePreset();

	Super::BeginPlay();
}

#if WITH_EDITOR
void AStalkerCharacter::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// show the preset's values in the Details panel right away
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(AStalkerCharacter, Intelligence))
	{
		ApplyIntelligencePreset();
	}
}
#endif

void AStalkerCharacter::SetIntelligence(EStalkerIntelligence NewIntelligence)
{
	Intelligence = NewIntelligence;
	ApplyIntelligencePreset();
}

void AStalkerCharacter::ApplyIntelligencePreset()
{
	if (Intelligence == EStalkerIntelligence::None)
	{
		return;
	}

	const int32 Index = static_cast<int32>(Intelligence) - 1;
	if (Index < 0 || Index >= static_cast<int32>(UE_ARRAY_COUNT(StalkerCharacterPrivate::IntelligencePresets)))
	{
		return;
	}

	const StalkerCharacterPrivate::FIntelligencePreset& Preset = StalkerCharacterPrivate::IntelligencePresets[Index];

	SightRange = Preset.SightRange;
	SightHalfAngle = Preset.SightHalfAngle;
	MinNoticeTime = Preset.MinNoticeTime;
	MaxNoticeTime = Preset.MaxNoticeTime;
	CrouchSightScale = Preset.CrouchSightScale;
	InvestigateAwareness = Preset.InvestigateAwareness;
	AwarenessDecay = Preset.AwarenessDecay;
	DarkVisibility = Preset.DarkVisibility;
	BeamNoticeScale = Preset.BeamNoticeScale;
	bNoticesLightSpots = Preset.bNoticesLightSpots;
	LightSpotNoticeTime = Preset.LightSpotNoticeTime;

	HearingRange = Preset.HearingRange;
	WallHearingScale = Preset.WallHearingScale;

	SearchRadius = Preset.SearchRadius;
	SearchTime = Preset.SearchTime;
	InvestigateSearchTime = Preset.InvestigateSearchTime;
	HidingSpotCheckChance = Preset.HidingSpotCheckChance;
	HeardHidingCheckChance = Preset.HeardHidingCheckChance;

	WitnessTime = Preset.WitnessTime;
	FindChance = Preset.FindChance;
	FindChanceHoldingBreath = Preset.FindChanceHoldingBreath;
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

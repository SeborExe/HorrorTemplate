// Copyright Epic Games, Inc. All Rights Reserved.

#include "StalkerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "HorrorCameraShakes.h"
#include "StalkerAIController.h"
#include "StalkerSoundComponent.h"
#include "HorrorThreatMusic.h"
#include "HorrorSettings.h"
#include "HorrorTemplate.h"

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

	Sounds = CreateDefaultSubobject<UStalkerSoundComponent>(TEXT("Sounds"));
}

void AStalkerCharacter::BeginPlay()
{
	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(JumpscareSound, &UHorrorProjectSettings::JumpscareSound);

	// the preset (shifted by the difficulty) wins over values changed by hand while it was picked
	ApplyIntelligencePreset();

	if (UHorrorDifficultySubsystem* DifficultySubsystem = UHorrorDifficultySubsystem::Get(this))
	{
		DifficultySubsystem->OnDifficultyChanged.AddUniqueDynamic(this, &AStalkerCharacter::HandleDifficultyChanged);
	}

	if (UHorrorThreatMusicSubsystem* ThreatMusic = UHorrorThreatMusicSubsystem::Get(this))
	{
		ThreatMusic->RegisterStalker(this);
	}

	Super::BeginPlay();
}

void AStalkerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHorrorDifficultySubsystem* DifficultySubsystem = UHorrorDifficultySubsystem::Get(this))
	{
		DifficultySubsystem->OnDifficultyChanged.RemoveDynamic(this, &AStalkerCharacter::HandleDifficultyChanged);
	}

	if (UHorrorThreatMusicSubsystem* ThreatMusic = UHorrorThreatMusicSubsystem::Get(this))
	{
		ThreatMusic->UnregisterStalker(this);
	}

	Super::EndPlay(EndPlayReason);
}

// ---------- save

FSaveKitPolicy AStalkerCharacter::GetSavePolicy_Implementation() const
{
	FSaveKitPolicy Policy;
	Policy.bSaveTransform = true;
	// only for stalkers spawned at runtime (Spawn Stalker): spawned again on load. Placed ones go by name
	Policy.bRespawn = true;
	return Policy;
}

void AStalkerCharacter::OnPreSave_Implementation()
{
	if (const AStalkerAIController* AI = GetStalkerController())
	{
		AI->CaptureSaveState(SaveState);
	}
	else
	{
		SaveState.State = EStalkerState::Dormant;
	}

	SaveState.bPresent = !IsHidden();
	SaveState.bValid = true;
}

void AStalkerCharacter::OnPostRestore_Implementation()
{
	// a script may have changed the intelligence (Set Intelligence, saved)
	ApplyIntelligencePreset();

	if (!SaveState.bValid)
	{
		return;
	}

	if (AStalkerAIController* AI = GetStalkerController())
	{
		AI->RestoreSaveState(SaveState);
	}
	else
	{
		// restored before possession: the controller picks it up in OnPossess
		bPendingRestore = true;
	}
}

bool AStalkerCharacter::ConsumePendingRestore()
{
	const bool bWasPending = bPendingRestore;
	bPendingRestore = false;
	return bWasPending;
}

void AStalkerCharacter::HandleDifficultyChanged(EHorrorDifficulty NewDifficulty)
{
	ApplyIntelligencePreset();
}

// ---------- spawning

AStalkerCharacter* AStalkerCharacter::SpawnStalker(const UObject* WorldContextObject, TSubclassOf<AStalkerCharacter> StalkerClass,
	FVector Location, FRotator Rotation, AStalkerRoute* Route, bool bStartActive)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World || !StalkerClass)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Spawn Stalker: no world or no Stalker Class."));
		return nullptr;
	}

	// Location is a floor point: on the NavMesh if one is close, then the capsule's centre above it
	FVector Floor = Location;
	if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(World))
	{
		FNavLocation NavLocation;
		if (NavSystem->ProjectPointToNavigation(Location, NavLocation, FVector(100.0f, 100.0f, 250.0f)))
		{
			Floor = NavLocation.Location;
		}
	}

	const AStalkerCharacter* Defaults = StalkerClass->GetDefaultObject<AStalkerCharacter>();
	const UCapsuleComponent* DefaultCapsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;
	const float HalfHeight = DefaultCapsule ? DefaultCapsule->GetScaledCapsuleHalfHeight() : 88.0f;

	const FTransform SpawnTransform(FRotator(0.0f, Rotation.Yaw, 0.0f), Floor + FVector(0.0f, 0.0f, HalfHeight + 2.0f));

	// deferred: the route and start state must be set before the controller possesses it (OnPossess reads them)
	AStalkerCharacter* Stalker = World->SpawnActorDeferred<AStalkerCharacter>(StalkerClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Stalker)
	{
		return nullptr;
	}

	Stalker->StartRoute = Route;
	Stalker->bStartActive = bStartActive;
	Stalker->FinishSpawning(SpawnTransform);

	return Stalker;
}

AStalkerCharacter* AStalkerCharacter::SpawnStalkerAt(const UObject* WorldContextObject, TSubclassOf<AStalkerCharacter> StalkerClass,
	AActor* SpawnPoint, AStalkerRoute* Route, bool bStartActive)
{
	if (!SpawnPoint)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Spawn Stalker At: no Spawn Point."));
		return nullptr;
	}

	return SpawnStalker(WorldContextObject, StalkerClass, SpawnPoint->GetActorLocation(), SpawnPoint->GetActorRotation(), Route, bStartActive);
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

EStalkerIntelligence AStalkerCharacter::GetIntelligenceForDifficulty(EStalkerIntelligence BaseIntelligence, EHorrorDifficulty Difficulty)
{
	if (BaseIntelligence == EStalkerIntelligence::None)
	{
		return BaseIntelligence;
	}

	const int32 Shift = Difficulty == EHorrorDifficulty::Easy ? -1 : (Difficulty == EHorrorDifficulty::Hard ? 1 : 0);
	const int32 Value = FMath::Clamp(static_cast<int32>(BaseIntelligence) + Shift,
		static_cast<int32>(EStalkerIntelligence::SuperStupid), static_cast<int32>(EStalkerIntelligence::Genius));
	return static_cast<EStalkerIntelligence>(Value);
}

EStalkerIntelligence AStalkerCharacter::GetEffectiveIntelligence() const
{
	if (!bAffectedByDifficulty)
	{
		return Intelligence;
	}

	// outside a game (editor Details panel) there is no subsystem: Normal
	const UHorrorDifficultySubsystem* DifficultySubsystem = UHorrorDifficultySubsystem::Get(this);
	const EHorrorDifficulty Difficulty = DifficultySubsystem ? DifficultySubsystem->GetDifficulty() : EHorrorDifficulty::Normal;
	return GetIntelligenceForDifficulty(Intelligence, Difficulty);
}

void AStalkerCharacter::ApplyIntelligencePreset()
{
	const EStalkerIntelligence Effective = GetEffectiveIntelligence();
	if (Effective == EStalkerIntelligence::None)
	{
		return;
	}

	const int32 Index = static_cast<int32>(Effective) - 1;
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

	if (Sounds)
	{
		Sounds->HandleStateChanged(NewState);
	}

	if (NewState == EStalkerState::Chase)
	{
		if (UHorrorThreatMusicSubsystem* ThreatMusic = UHorrorThreatMusicSubsystem::Get(this))
		{
			ThreatMusic->NotifyChaseStarted(this);
		}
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

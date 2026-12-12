// Copyright Epic Games, Inc. All Rights Reserved.

#include "StalkerAIController.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "DoorActor.h"
#include "FearComponent.h"
#include "HidingComponent.h"
#include "HidingSpot.h"
#include "LightItem.h"
#include "HorrorCameraLibrary.h"
#include "HorrorGameFlow.h"
#include "HorrorLightLevel.h"
#include "HorrorNoise.h"
#include "SceneControlComponent.h"
#include "StalkerCharacter.h"
#include "StalkerRoute.h"

namespace StalkerPrivate
{
	static TAutoConsoleVariable<int32> CVarDebug(
		TEXT("Horror.Stalker.Debug"), 0,
		TEXT("1 = draw the stalker's state, awareness, view cone, goal, search area and route"));

	/** Senses update this often */
	constexpr float SenseInterval = 0.1f;

	/** Doors ahead are looked for this often while moving */
	constexpr float DoorCheckInterval = 0.15f;

	/** No progress for this long while moving = stuck, the move fails */
	constexpr float StuckTime = 2.5f;

	/** A door it opened itself makes noises it ignores for this long */
	constexpr float OwnDoorNoiseTime = 2.5f;

	const FName NAME_Gasp(TEXT("Gasp"));
	const FName NAME_Hiding(TEXT("Hiding"));
	const FName NAME_Door(TEXT("Door"));
}

AStalkerAIController::AStalkerAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

// ---------------------------------------------------------------- possession

void AStalkerAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Stalker = Cast<AStalkerCharacter>(InPawn);

	if (UHorrorNoiseSubsystem* Noise = UHorrorNoiseLibrary::GetNoiseSubsystem(this))
	{
		Noise->OnNoise.AddUniqueDynamic(this, &AStalkerAIController::HandleNoise);
	}

	AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return;
	}

	SetControlRotation(StalkerPawn->GetActorRotation());

	if (StalkerPawn->StartRoute)
	{
		Route = StalkerPawn->StartRoute;
	}

	// a save was applied before this controller existed
	if (StalkerPawn->ConsumePendingRestore())
	{
		RestoreSaveState(StalkerPawn->GetSaveState());
		return;
	}

	if (StalkerPawn->bStartActive)
	{
		ReturnToDefault();
	}
	else
	{
		SetState(EStalkerState::Dormant);
	}
}

void AStalkerAIController::OnUnPossess()
{
	if (UHorrorNoiseSubsystem* Noise = UHorrorNoiseLibrary::GetNoiseSubsystem(this))
	{
		Noise->OnNoise.RemoveDynamic(this, &AStalkerAIController::HandleNoise);
	}

	Stalker.Reset();
	Super::OnUnPossess();
}

void AStalkerAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHorrorNoiseSubsystem* Noise = UHorrorNoiseLibrary::GetNoiseSubsystem(this))
	{
		Noise->OnNoise.RemoveDynamic(this, &AStalkerAIController::HandleNoise);
	}

	// don't leave a wardrobe hanging open
	if (AHidingSpot* Spot = CheckSpot.Get(); Spot && bSpotDoorsOpen)
	{
		Spot->EndInspect();
	}

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- commands

void AStalkerAIController::Activate()
{
	if (AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->SetPresent(true);
	}

	ReturnToDefault();
}

void AStalkerAIController::Deactivate(bool bHide)
{
	StopMove();
	StopLookingAround();
	SetState(EStalkerState::Dormant);
	Awareness = 0.0f;
	bCanSeePlayer = false;

	if (bHide)
	{
		if (AStalkerCharacter* StalkerPawn = Stalker.Get())
		{
			StalkerPawn->SetPresent(false);
		}
	}
}

void AStalkerAIController::AppearAt(bool bActivate)
{
	StopMove();

	if (AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->SetPresent(true);
	}

	if (bActivate)
	{
		ReturnToDefault();
	}
}

void AStalkerAIController::FollowRoute(AStalkerRoute* NewRoute, bool bStartAtNearest)
{
	Route = NewRoute;
	RouteDirection = 1;
	RouteFailures = 0;
	PreviousRouteIndex = INDEX_NONE;

	if (!NewRoute || NewRoute->GetNumPoints() == 0 || !GetPawn())
	{
		StandStill();
		return;
	}

	RouteIndex = bStartAtNearest ? NewRoute->FindNearestPoint(GetPawn()->GetActorLocation()) : 0;
	SetState(EStalkerState::Patrol);
	StopLookingAround();
	bWaiting = false;
	MoveToRoutePoint();
}

void AStalkerAIController::GoTo(const FVector& Location, EStalkerPace Pace, bool bIgnorePlayer)
{
	bScriptIgnoresPlayer = bIgnorePlayer;
	ScriptPace = Pace;
	SetState(EStalkerState::ScriptedMove);
	StopLookingAround();

	if (!StartMove(Location, GetPaceSpeed(Pace), 50.0f))
	{
		// no way there: report it anyway so a script waiting on it goes on
		if (AStalkerCharacter* StalkerPawn = Stalker.Get())
		{
			StalkerPawn->OnArrived.Broadcast();
		}
		StandStill();
	}
}

void AStalkerAIController::Investigate(const FVector& Location, float Loudness, AHidingSpot* InSuspectSpot)
{
	InvestigateLocation = Location;
	InvestigateLoudness = Loudness;
	InvestigateStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	SuspectSpot = InSuspectSpot;
	bInvestigatingSight = false;

	SetState(EStalkerState::Investigate);
	StopLookingAround();
	bWaiting = false;

	// a hiding spot: go to its front, not into the furniture
	const FVector Goal = InSuspectSpot ? InSuspectSpot->GetInspectLocation() : Location;
	const float Speed = GetPaceSpeed(Loudness >= 0.6f || InSuspectSpot ? EStalkerPace::Hurry : EStalkerPace::Walk);

	if (!StartMove(Goal, Speed, 80.0f))
	{
		// unreachable (other floor, behind a bolted door): look that way for a moment
		MoveResult = EMoveResult::Failed;
	}
}

void AStalkerAIController::SearchArea(const FVector& Center, float Radius, float Duration, EStalkerPace Pace)
{
	SearchCenter = Center;
	SearchAreaRadius = FMath::Max(Radius, 100.0f);
	SearchTimeLeft = FMath::Max(Duration, 0.0f);
	SearchPace = Pace;
	CheckedSpots.Reset();

	SetState(EStalkerState::Search);
	NextSearchStep();
}

void AStalkerAIController::CheckHidingSpot(AHidingSpot* Spot, bool bKnowsPlayerInside)
{
	if (!Spot)
	{
		return;
	}

	// switching spots mid-check: shut the first one
	if (bSpotDoorsOpen)
	{
		if (AHidingSpot* OldSpot = CheckSpot.Get())
		{
			OldSpot->EndInspect();
			if (AStalkerCharacter* StalkerPawn = Stalker.Get())
			{
				StalkerPawn->NotifyInspecting(OldSpot, false);
			}
		}
		bSpotDoorsOpen = false;
	}

	// a check started from a search goes back to it afterwards
	bReturnToSearchAfterCheck = State == EStalkerState::Search || (State == EStalkerState::CheckHidingSpot && bReturnToSearchAfterCheck);

	CheckSpot = Spot;
	bKnowsPlayerInSpot = bKnowsPlayerInside;
	CheckPhase = ECheckPhase::Approach;
	CheckTimer = 0.0f;
	CheckedSpots.AddUnique(TWeakObjectPtr<AHidingSpot>(Spot));

	SetState(EStalkerState::CheckHidingSpot);
	StopLookingAround();

	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const float Speed = bKnowsPlayerInside && StalkerPawn ? StalkerPawn->ChaseSpeed : GetPaceSpeed(EStalkerPace::Hurry);

	if (!StartMove(Spot->GetInspectLocation(), Speed, 40.0f))
	{
		MoveResult = EMoveResult::Failed;
	}
}

void AStalkerAIController::StartChase()
{
	if (APawn* PlayerPawn = GetPlayerPawn())
	{
		LastKnownLocation = PlayerPawn->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();
	}

	Awareness = 1.0f;
	BeginChase();
}

void AStalkerAIController::LeaveTo(const FVector& Location, bool bInHideOnArrival)
{
	bHideOnArrival = bInHideOnArrival;
	Awareness = 0.0f;
	bCanSeePlayer = false;
	SetState(EStalkerState::Leaving);
	StopLookingAround();

	if (!StartMove(Location, GetPaceSpeed(EStalkerPace::Walk), 60.0f))
	{
		MoveResult = EMoveResult::Failed;
	}
}

void AStalkerAIController::StandStill()
{
	StopMove();
	StopLookingAround();
	SetState(EStalkerState::Idle);
}

// ---------------------------------------------------------------- save

void AStalkerAIController::CaptureSaveState(FStalkerSaveState& Out) const
{
	Out.State = State;
	Out.Route = Route.Get();
	Out.RouteIndex = RouteIndex;
	Out.PreviousRouteIndex = PreviousRouteIndex;
	Out.RouteDirection = RouteDirection;
	Out.MoveGoal = MoveGoal;
	Out.MovePace = ScriptPace;
	Out.bScriptIgnoresPlayer = bScriptIgnoresPlayer;
	Out.bHideOnArrival = bHideOnArrival;
}

void AStalkerAIController::RestoreSaveState(const FStalkerSaveState& In)
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return;
	}

	// whatever it was doing in this world before the load (a restore can come into a running level)
	StopMove();
	StopLookingAround();
	Awareness = 0.0f;
	bCanSeePlayer = false;
	bPlayerWasHidden = false;
	bSearchAfterChase = false;
	LightSpotTimer = 0.0f;

	if (const UWorld* World = GetWorld())
	{
		SenseGraceEndTime = World->GetTimeSeconds() + StalkerPawn->PostLoadGraceTime;
	}

	StalkerPawn->SetPresent(In.bPresent);
	Route = In.Route;

	switch (In.State)
	{
	case EStalkerState::Dormant:
		SetState(EStalkerState::Dormant);
		return;

	case EStalkerState::ScriptedMove:
		GoTo(In.MoveGoal, In.MovePace, In.bScriptIgnoresPlayer);
		return;

	case EStalkerState::Leaving:
		LeaveTo(In.MoveGoal, In.bHideOnArrival);
		return;

	case EStalkerState::Idle:
		StandStill();
		return;

	default:
		break;
	}

	// patrol, or calmed down from a check / search / chase: the route from the saved point
	const AStalkerRoute* CurrentRoute = Route.Get();
	if (!CurrentRoute || CurrentRoute->GetNumPoints() == 0)
	{
		StandStill();
		return;
	}

	const int32 NumPoints = CurrentRoute->GetNumPoints();
	RouteIndex = In.RouteIndex >= 0 && In.RouteIndex < NumPoints ? In.RouteIndex : CurrentRoute->FindNearestPoint(StalkerPawn->GetActorLocation());
	PreviousRouteIndex = In.PreviousRouteIndex >= 0 && In.PreviousRouteIndex < NumPoints ? In.PreviousRouteIndex : INDEX_NONE;
	RouteDirection = In.RouteDirection >= 0 ? 1 : -1;
	RouteFailures = 0;

	SetState(EStalkerState::Patrol);
	bWaiting = false;
	MoveToRoutePoint();
}

// ---------------------------------------------------------------- state

void AStalkerAIController::SetState(EStalkerState NewState)
{
	if (NewState == State)
	{
		return;
	}

	const EStalkerState OldState = State;

	// leaving a spot check halfway: shut what it opened
	if (OldState == EStalkerState::CheckHidingSpot && bSpotDoorsOpen)
	{
		if (AHidingSpot* Spot = CheckSpot.Get())
		{
			Spot->EndInspect();
			if (AStalkerCharacter* StalkerPawn = Stalker.Get())
			{
				StalkerPawn->NotifyInspecting(Spot, false);
			}
		}
		bSpotDoorsOpen = false;
	}

	State = NewState;
	bWaiting = false;

	if (AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->NotifyStateChanged(NewState, OldState);
	}
}

void AStalkerAIController::ReturnToDefault()
{
	if (AStalkerRoute* CurrentRoute = Route.Get(); CurrentRoute && CurrentRoute->GetNumPoints() > 0)
	{
		FollowRoute(CurrentRoute, true);
	}
	else
	{
		StandStill();
	}
}

bool AStalkerAIController::HasSenses() const
{
	// just loaded: give the player a moment
	if (const UWorld* World = GetWorld(); World && World->GetTimeSeconds() < SenseGraceEndTime)
	{
		return false;
	}

	switch (State)
	{
	case EStalkerState::Dormant:
	case EStalkerState::Catching:
	case EStalkerState::Leaving:
		return false;

	case EStalkerState::ScriptedMove:
		return !bScriptIgnoresPlayer;

	default:
		return true;
	}
}

// ---------------------------------------------------------------- tick

void AStalkerAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Stalker.IsValid() || State == EStalkerState::Dormant)
	{
		return;
	}

	// the game is over: everything stops (the catch itself keeps its pose)
	if (State != EStalkerState::Catching && UHorrorGameFlowLibrary::IsGameOver(this))
	{
		StopMove();
		SetState(EStalkerState::Idle);
		return;
	}

	UpdateMovement(DeltaSeconds);

	if (HasSenses())
	{
		SenseTimer -= DeltaSeconds;
		if (SenseTimer <= 0.0f)
		{
			UpdateSenses(StalkerPrivate::SenseInterval - SenseTimer);
			SenseTimer = StalkerPrivate::SenseInterval;
		}
	}

	// senses may have changed the state
	switch (State)
	{
	case EStalkerState::Idle:
		UpdateLookAround(DeltaSeconds);
		break;
	case EStalkerState::Patrol:
		TickPatrol(DeltaSeconds);
		break;
	case EStalkerState::ScriptedMove:
		TickScriptedMove();
		break;
	case EStalkerState::Investigate:
		TickInvestigate(DeltaSeconds);
		break;
	case EStalkerState::Chase:
		TickChase();
		break;
	case EStalkerState::Search:
		TickSearch(DeltaSeconds);
		break;
	case EStalkerState::CheckHidingSpot:
		TickCheckSpot(DeltaSeconds);
		break;
	case EStalkerState::Leaving:
		TickLeaving();
		break;
	default:
		break;
	}

#if ENABLE_DRAW_DEBUG
	if (StalkerPrivate::CVarDebug.GetValueOnGameThread() > 0)
	{
		DrawDebug();
	}
#endif
}

void AStalkerAIController::TickPatrol(float DeltaSeconds)
{
	AStalkerRoute* CurrentRoute = Route.Get();
	if (!CurrentRoute)
	{
		StandStill();
		return;
	}

	if (bWaiting)
	{
		UpdateLookAround(DeltaSeconds);
		WaitTimer -= DeltaSeconds;
		if (WaitTimer > 0.0f)
		{
			return;
		}

		bWaiting = false;
		StopLookingAround();
	}
	else
	{
		const EMoveResult Result = ConsumeMoveResult();
		if (Result == EMoveResult::None)
		{
			return;
		}

		if (Result == EMoveResult::Arrived)
		{
			RouteFailures = 0;
			const FStalkerWaypoint* Point = CurrentRoute->GetPoint(RouteIndex);

			// the point's stop, stretched or shortened; or now and then a stop where there is none
			float Wait = Point ? CurrentRoute->RandomizeWait(Point->WaitTime) : 0.0f;
			bool bLook = Point && Point->bLookAround;
			if (Wait <= 0.0f && CurrentRoute->RollRandomPause(Wait))
			{
				bLook = true;
			}

			if (Wait > 0.0f)
			{
				bWaiting = true;
				WaitTimer = Wait;
				if (bLook)
				{
					StartLookingAround(Wait);
				}
				return;
			}
		}
		else if (++RouteFailures > CurrentRoute->GetNumPoints())
		{
			// no point of the route can be reached
			StandStill();
			return;
		}
	}

	// next point
	const int32 Next = CurrentRoute->GetNextPoint(RouteIndex, PreviousRouteIndex, RouteDirection);
	if (Next == INDEX_NONE)
	{
		Route.Reset();
		StandStill();
		if (AStalkerCharacter* StalkerPawn = Stalker.Get())
		{
			StalkerPawn->OnRouteFinished.Broadcast();
		}
		return;
	}

	PreviousRouteIndex = RouteIndex;
	RouteIndex = Next;
	MoveToRoutePoint();
}

void AStalkerAIController::MoveToRoutePoint()
{
	const AStalkerRoute* CurrentRoute = Route.Get();
	if (!CurrentRoute)
	{
		return;
	}

	if (!StartMove(CurrentRoute->GetPointLocation(RouteIndex), GetPaceSpeed(EStalkerPace::Walk), 40.0f))
	{
		MoveResult = EMoveResult::Failed;
	}
}

void AStalkerAIController::TickScriptedMove()
{
	if (ConsumeMoveResult() == EMoveResult::None)
	{
		return;
	}

	StandStill();
	if (AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->OnArrived.Broadcast();
	}
}

void AStalkerAIController::TickInvestigate(float DeltaSeconds)
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();

	if (!bWaiting)
	{
		// still sees what it came to look at: keep walking towards it, staring
		if (bInvestigatingSight && bCanSeePlayer)
		{
			if (FVector::DistSquared(MoveGoal, LastKnownLocation) > FMath::Square(150.0f))
			{
				StartMove(LastKnownLocation, GetPaceSpeed(EStalkerPace::Walk), 80.0f);
			}
			SetFocalPoint(LastKnownLocation + FVector(0.0f, 0.0f, 60.0f), EAIFocusPriority::Gameplay);
		}

		if (ConsumeMoveResult() == EMoveResult::None)
		{
			return;
		}

		// heard someone get into a hiding spot here: maybe look into it
		if (AHidingSpot* Spot = SuspectSpot.Get(); Spot && StalkerPawn && FMath::FRand() < StalkerPawn->HeardHidingCheckChance)
		{
			SuspectSpot.Reset();
			bReturnToSearchAfterCheck = false;
			SearchCenter = InvestigateLocation;
			SearchAreaRadius = StalkerPawn->SearchRadius * 0.6f;
			SearchTimeLeft = StalkerPawn->InvestigateSearchTime;
			SearchPace = EStalkerPace::Walk;
			CheckedSpots.Reset();
			CheckHidingSpot(Spot, false);
			bReturnToSearchAfterCheck = true;
			return;
		}

		bWaiting = true;
		WaitTimer = StalkerPawn ? StalkerPawn->LookAroundTime : 2.5f;
		StartLookingAround(WaitTimer);
		return;
	}

	UpdateLookAround(DeltaSeconds);
	WaitTimer -= DeltaSeconds;
	if (WaitTimer > 0.0f)
	{
		return;
	}

	StopLookingAround();

	// nothing there: a short look around the area
	if (StalkerPawn && StalkerPawn->InvestigateSearchTime > 0.0f)
	{
		SearchArea(InvestigateLocation, StalkerPawn->SearchRadius * 0.6f, StalkerPawn->InvestigateSearchTime, EStalkerPace::Walk);
	}
	else
	{
		ReturnToDefault();
	}
}

void AStalkerAIController::TickChase()
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	APawn* PlayerPawn = GetPlayerPawn();
	if (!StalkerPawn || !PlayerPawn)
	{
		ReturnToDefault();
		return;
	}

	if (bCanSeePlayer)
	{
		if (FVector::Dist(StalkerPawn->GetActorLocation(), PlayerPawn->GetActorLocation()) <= StalkerPawn->CatchRange)
		{
			CatchPlayer(nullptr);
			return;
		}

		// straight after the player while in sight
		if (MoveGoalActor.Get() != PlayerPawn || MoveResult != EMoveResult::Moving)
		{
			StartMoveToActor(PlayerPawn, StalkerPawn->ChaseSpeed, StalkerPawn->CatchRange * 0.5f);
		}
		return;
	}

	// out of sight: to where it last saw (or heard) them - no cheating
	if (MoveGoalActor.IsValid() || FVector::DistSquared(MoveGoal, LastKnownLocation) > FMath::Square(100.0f))
	{
		if (!StartMove(LastKnownLocation, StalkerPawn->ChaseSpeed, 60.0f))
		{
			MoveResult = EMoveResult::Failed;
		}
	}

	if (ConsumeMoveResult() == EMoveResult::None)
	{
		return;
	}

	// got there and the player is gone
	if (AHidingSpot* Spot = SuspectSpot.Get(); Spot && FMath::FRand() < StalkerPawn->HeardHidingCheckChance)
	{
		SuspectSpot.Reset();
		SearchCenter = LastKnownLocation;
		SearchAreaRadius = StalkerPawn->SearchRadius;
		SearchTimeLeft = StalkerPawn->SearchTime;
		SearchPace = EStalkerPace::Hurry;
		CheckedSpots.Reset();
		bSearchAfterChase = true;
		CheckHidingSpot(Spot, false);
		bReturnToSearchAfterCheck = true;
		return;
	}

	SuspectSpot.Reset();
	bSearchAfterChase = true;
	SearchArea(LastKnownLocation, StalkerPawn->SearchRadius, StalkerPawn->SearchTime, EStalkerPace::Hurry);
}

void AStalkerAIController::TickSearch(float DeltaSeconds)
{
	SearchTimeLeft -= DeltaSeconds;

	if (bWaiting)
	{
		UpdateLookAround(DeltaSeconds);
		WaitTimer -= DeltaSeconds;
		if (WaitTimer > 0.0f)
		{
			return;
		}

		bWaiting = false;
		StopLookingAround();
	}
	else
	{
		const EMoveResult Result = ConsumeMoveResult();
		if (Result == EMoveResult::None)
		{
			return;
		}

		if (Result == EMoveResult::Arrived && SearchTimeLeft > 0.0f)
		{
			const AStalkerCharacter* StalkerPawn = Stalker.Get();
			bWaiting = true;
			WaitTimer = (StalkerPawn ? StalkerPawn->LookAroundTime : 2.5f) * FMath::FRandRange(0.6f, 1.2f);
			StartLookingAround(WaitTimer);
			return;
		}
	}

	if (SearchTimeLeft <= 0.0f)
	{
		const bool bWasChase = bSearchAfterChase;
		bSearchAfterChase = false;
		ReturnToDefault();

		if (bWasChase)
		{
			if (AStalkerCharacter* StalkerPawn = Stalker.Get())
			{
				StalkerPawn->OnPlayerLost.Broadcast();
			}
		}
		return;
	}

	NextSearchStep();
}

void AStalkerAIController::NextSearchStep()
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return;
	}

	bWaiting = false;
	StopLookingAround();

	// now and then: a hiding spot nearby
	if (FMath::FRand() < StalkerPawn->HidingSpotCheckChance)
	{
		if (AHidingSpot* Spot = FindSpotToCheck())
		{
			CheckHidingSpot(Spot, false);
			return;
		}
	}

	// a random reachable point in the area
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation Point;
	if (NavSystem && NavSystem->GetRandomReachablePointInRadius(SearchCenter, SearchAreaRadius, Point))
	{
		if (StartMove(Point.Location, GetPaceSpeed(SearchPace), 50.0f))
		{
			return;
		}
	}

	// nowhere to go: stand and look around
	bWaiting = true;
	WaitTimer = StalkerPawn->LookAroundTime;
	StartLookingAround(WaitTimer);
}

AHidingSpot* AStalkerAIController::FindSpotToCheck() const
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return nullptr;
	}

	AHidingSpot* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();

	for (TActorIterator<AHidingSpot> It(GetWorld()); It; ++It)
	{
		AHidingSpot* Spot = *It;
		if (!Spot || CheckedSpots.Contains(TWeakObjectPtr<AHidingSpot>(Spot)))
		{
			continue;
		}

		const FVector Front = Spot->GetInspectLocation();
		if (FVector::DistSquared(Front, SearchCenter) > FMath::Square(SearchAreaRadius + 300.0f))
		{
			continue;
		}

		const float Distance = FVector::DistSquared(Front, MyPawn->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Spot;
		}
	}

	return Best;
}

void AStalkerAIController::TickCheckSpot(float DeltaSeconds)
{
	AHidingSpot* Spot = CheckSpot.Get();
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!Spot || !StalkerPawn)
	{
		FinishSpotCheck();
		return;
	}

	switch (CheckPhase)
	{
	case ECheckPhase::Approach:
	{
		const EMoveResult Result = ConsumeMoveResult();
		if (Result == EMoveResult::None)
		{
			return;
		}

		// couldn't get all the way: fine if it is close, else give up on this one
		if (Result == EMoveResult::Failed && FVector::Dist2D(StalkerPawn->GetActorLocation(), Spot->GetInspectLocation()) > 200.0f)
		{
			FinishSpotCheck();
			return;
		}

		SetFocalPoint(Spot->GetHideCamera()->GetComponentLocation(), EAIFocusPriority::Gameplay);
		CheckPhase = ECheckPhase::Face;
		CheckTimer = bKnowsPlayerInSpot ? 0.3f : 0.7f;
		return;
	}

	case ECheckPhase::Face:
		CheckTimer -= DeltaSeconds;
		if (CheckTimer > 0.0f)
		{
			return;
		}

		// it knows: no peeking, straight to the grab
		if (bKnowsPlayerInSpot && Spot->IsPlayerInside())
		{
			CatchPlayer(Spot);
			return;
		}

		Spot->BeginInspect(StalkerPawn->InspectDoorAlpha);
		bSpotDoorsOpen = true;
		StalkerPawn->NotifyInspecting(Spot, true);
		CheckPhase = ECheckPhase::Look;
		CheckTimer = StalkerPawn->InspectTime;
		return;

	case ECheckPhase::Look:
	{
		CheckTimer -= DeltaSeconds;
		if (CheckTimer > 0.0f)
		{
			return;
		}

		// is the player in there, and does it notice them?
		if (Spot->IsPlayerInside())
		{
			const UHidingComponent* Hider = Spot->GetOccupant();
			const float Chance = bKnowsPlayerInSpot ? 1.0f
				: (Hider && Hider->IsHoldingBreath() ? StalkerPawn->FindChanceHoldingBreath : StalkerPawn->FindChance);

			if (FMath::FRand() < Chance)
			{
				StalkerPawn->NotifySpotChecked(Spot, true);
				CatchPlayer(Spot);
				return;
			}
		}

		StalkerPawn->NotifySpotChecked(Spot, false);
		Spot->EndInspect();
		bSpotDoorsOpen = false;
		StalkerPawn->NotifyInspecting(Spot, false);
		CheckPhase = ECheckPhase::Close;
		CheckTimer = 0.6f;
		return;
	}

	case ECheckPhase::Close:
		CheckTimer -= DeltaSeconds;
		if (CheckTimer <= 0.0f)
		{
			FinishSpotCheck();
		}
		return;
	}
}

void AStalkerAIController::FinishSpotCheck()
{
	ClearFocus(EAIFocusPriority::Gameplay);

	if (bReturnToSearchAfterCheck && SearchTimeLeft > 0.0f)
	{
		bReturnToSearchAfterCheck = false;
		SetState(EStalkerState::Search);
		NextSearchStep();
		return;
	}

	bReturnToSearchAfterCheck = false;

	// a check from a script or a gasp: look around there afterwards
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (StalkerPawn && GetPawn())
	{
		SearchArea(GetPawn()->GetActorLocation(), StalkerPawn->SearchRadius * 0.6f, StalkerPawn->InvestigateSearchTime, EStalkerPace::Walk);
	}
	else
	{
		ReturnToDefault();
	}
}

void AStalkerAIController::TickLeaving()
{
	if (ConsumeMoveResult() == EMoveResult::None)
	{
		return;
	}

	AStalkerCharacter* StalkerPawn = Stalker.Get();
	Deactivate(bHideOnArrival);

	if (StalkerPawn)
	{
		StalkerPawn->OnArrived.Broadcast();
	}
}

// ---------------------------------------------------------------- movement

float AStalkerAIController::GetPaceSpeed(EStalkerPace Pace) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return 150.0f;
	}

	switch (Pace)
	{
	case EStalkerPace::Hurry:
		return StalkerPawn->HurrySpeed;
	case EStalkerPace::Run:
		return StalkerPawn->ChaseSpeed;
	default:
		return StalkerPawn->WalkSpeed;
	}
}

bool AStalkerAIController::StartMove(const FVector& Goal, float Speed, float AcceptanceRadius)
{
	if (const AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->GetCharacterMovement()->MaxWalkSpeed = Speed;
	}

	// walking: the path decides where it faces
	ClearFocus(EAIFocusPriority::Gameplay);

	MoveGoal = Goal;
	MoveGoalActor.Reset();
	MoveResult = EMoveResult::None;
	StuckTimer = 0.0f;
	StuckCheckLocation = GetPawn() ? GetPawn()->GetActorLocation() : Goal;

	const EPathFollowingRequestResult::Type Request = MoveToLocation(Goal, AcceptanceRadius, /*bStopOnOverlap*/ true,
		/*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true, /*bCanStrafe*/ false);

	if (Request == EPathFollowingRequestResult::Failed)
	{
		MoveResult = EMoveResult::None;
		return false;
	}

	MoveResult = Request == EPathFollowingRequestResult::AlreadyAtGoal ? EMoveResult::Arrived : EMoveResult::Moving;
	return true;
}

bool AStalkerAIController::StartMoveToActor(AActor* Goal, float Speed, float AcceptanceRadius)
{
	if (const AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		StalkerPawn->GetCharacterMovement()->MaxWalkSpeed = Speed;
	}

	ClearFocus(EAIFocusPriority::Gameplay);

	MoveGoal = Goal ? Goal->GetActorLocation() : FVector::ZeroVector;
	MoveGoalActor = Goal;
	MoveResult = EMoveResult::None;
	StuckTimer = 0.0f;
	StuckCheckLocation = GetPawn() ? GetPawn()->GetActorLocation() : MoveGoal;

	const EPathFollowingRequestResult::Type Request = MoveToActor(Goal, AcceptanceRadius, /*bStopOnOverlap*/ true,
		/*bUsePathfinding*/ true, /*bCanStrafe*/ false);

	if (Request == EPathFollowingRequestResult::Failed)
	{
		MoveGoalActor.Reset();
		return false;
	}

	MoveResult = Request == EPathFollowingRequestResult::AlreadyAtGoal ? EMoveResult::Arrived : EMoveResult::Moving;
	return true;
}

void AStalkerAIController::StopMove()
{
	// clear first: StopMovement reports an aborted move
	MoveResult = EMoveResult::None;
	MoveGoalActor.Reset();
	DoorPauseTimer = 0.0f;
	StopMovement();
}

void AStalkerAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	// replaced by a new move or stopped on purpose: not an arrival
	if (MoveResult != EMoveResult::Moving || Result.IsInterrupted())
	{
		return;
	}

	MoveResult = Result.IsSuccess() ? EMoveResult::Arrived : EMoveResult::Failed;
	MoveGoalActor.Reset();
}

AStalkerAIController::EMoveResult AStalkerAIController::ConsumeMoveResult()
{
	if (MoveResult == EMoveResult::Arrived || MoveResult == EMoveResult::Failed)
	{
		const EMoveResult Result = MoveResult;
		MoveResult = EMoveResult::None;
		return Result;
	}

	return EMoveResult::None;
}

void AStalkerAIController::UpdateMovement(float DeltaSeconds)
{
	if (MoveResult != EMoveResult::Moving)
	{
		return;
	}

	// waiting for a door it just opened
	if (DoorPauseTimer > 0.0f)
	{
		DoorPauseTimer -= DeltaSeconds;
		if (DoorPauseTimer <= 0.0f)
		{
			ResumeMove(GetCurrentMoveRequestID());
		}
		StuckTimer = 0.0f;
		return;
	}

	DoorCheckTimer -= DeltaSeconds;
	if (DoorCheckTimer <= 0.0f)
	{
		DoorCheckTimer = StalkerPrivate::DoorCheckInterval;
		CheckDoorAhead();
		if (MoveResult != EMoveResult::Moving)
		{
			return;
		}
	}

	// stuck: barely moved for a while
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}

	StuckTimer += DeltaSeconds;
	if (FVector::DistSquared2D(MyPawn->GetActorLocation(), StuckCheckLocation) > FMath::Square(25.0f))
	{
		StuckTimer = 0.0f;
		StuckCheckLocation = MyPawn->GetActorLocation();
	}
	else if (StuckTimer > StalkerPrivate::StuckTime)
	{
		StopMove();
		MoveResult = EMoveResult::Failed;
	}
}

void AStalkerAIController::CheckDoorAhead()
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	UWorld* World = GetWorld();
	if (!StalkerPawn || !World)
	{
		return;
	}

	const float Radius = StalkerPawn->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Start = StalkerPawn->GetActorLocation();
	const FVector End = Start + StalkerPawn->GetActorForwardVector() * (Radius + 110.0f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerDoorCheck), false, StalkerPawn);
	if (APawn* PlayerPawn = GetPlayerPawn())
	{
		Params.AddIgnoredActor(PlayerPawn);
	}

	FHitResult Hit;
	if (!World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(20.0f), Params))
	{
		return;
	}

	// shut, ajar or closing; one already swinging open is left alone
	ADoorActor* Door = Cast<ADoorActor>(Hit.GetActor());
	if (!Door || (Door->IsOpen() && (Door->IsMoving() || Door->GetOpenAlpha() > 0.7f)))
	{
		return;
	}

	const float Now = World->GetTimeSeconds();

	if (Door->IsBolted() || (Door->IsLocked() && !StalkerPawn->bCanOpenLockedDoors))
	{
		// rattle it (once per try, a few times while chasing), then this way is closed
		const bool bNewTry = BlockingDoor.Get() != Door || Now - BlockingDoorTime > 10.0f;
		if (bNewTry)
		{
			BlockingDoor = Door;
			BlockingDoorRattles = 0;
		}

		if (BlockingDoorRattles < (State == EStalkerState::Chase ? 3 : 1) && Now - BlockingDoorTime > 1.2f)
		{
			++BlockingDoorRattles;
			BlockingDoorTime = Now;
			Door->Rattle(StalkerPawn);
			DoorsOpenedAt.Add(TWeakObjectPtr<ADoorActor>(Door), Now);
			StalkerPawn->NotifyDoorBlocked(Door);

			// stand at the door while rattling
			PauseMove(GetCurrentMoveRequestID());
			DoorPauseTimer = 1.0f;
			return;
		}

		BlockingDoorTime = Now;
		StopMove();
		MoveResult = EMoveResult::Failed;
		return;
	}

	// open it on the go (away from itself), thrown open while chasing
	const bool bChasing = State == EStalkerState::Chase || (State == EStalkerState::CheckHidingSpot && bKnowsPlayerInSpot);
	Door->OpenTo(1.0f, bChasing ? StalkerPawn->ChaseDoorOpenTime : -1.0f, StalkerPawn);
	DoorsOpenedAt.Add(TWeakObjectPtr<ADoorActor>(Door), Now);

	PauseMove(GetCurrentMoveRequestID());
	DoorPauseTimer = bChasing ? 0.15f : 0.5f;
}

// ---------------------------------------------------------------- looking around

void AStalkerAIController::StartLookingAround(float Duration)
{
	bLookingAround = Duration > 0.0f;
	LookTimer = 0.3f;
	LookBaseYaw = GetPawn() ? GetPawn()->GetActorRotation().Yaw : 0.0f;
}

void AStalkerAIController::UpdateLookAround(float DeltaSeconds)
{
	const APawn* MyPawn = GetPawn();
	if (!bLookingAround || !MyPawn)
	{
		return;
	}

	LookTimer -= DeltaSeconds;
	if (LookTimer > 0.0f)
	{
		return;
	}

	LookTimer = FMath::FRandRange(0.9f, 1.8f);

	// a glance somewhere within ±80 degrees of where it stopped
	const float Yaw = LookBaseYaw + FMath::FRandRange(-80.0f, 80.0f);
	const FVector Direction = FRotator(0.0f, Yaw, 0.0f).Vector();
	SetFocalPoint(MyPawn->GetPawnViewLocation() + Direction * 300.0f, EAIFocusPriority::Gameplay);
}

void AStalkerAIController::StopLookingAround()
{
	if (bLookingAround)
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}
	bLookingAround = false;
}

// ---------------------------------------------------------------- senses

APawn* AStalkerAIController::GetPlayerPawn() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

UHidingComponent* AStalkerAIController::GetPlayerHiding() const
{
	const APawn* PlayerPawn = GetPlayerPawn();
	return PlayerPawn ? PlayerPawn->FindComponentByClass<UHidingComponent>() : nullptr;
}

void AStalkerAIController::UpdateSenses(float DeltaSeconds)
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	APawn* PlayerPawn = GetPlayerPawn();
	if (!StalkerPawn || !PlayerPawn)
	{
		bCanSeePlayer = false;
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	UHidingComponent* Hiding = PlayerPawn->FindComponentByClass<UHidingComponent>();
	const bool bPlayerHidden = Hiding && Hiding->IsHidden();

	// how well the player can be seen: lamps around them, their own flashlight, its beam in its face
	UpdatePlayerLight(PlayerPawn);

	float Distance = 0.0f;
	bCanSeePlayer = !bPlayerHidden && CheckSight(PlayerPawn, Distance);

	// peeking out of a hiding spot: the face shows, the more the player leans out the more
	AHidingSpot* PeekSpot = bPlayerHidden ? Hiding->GetSpot() : nullptr;
	bSeesPeekingPlayer = PeekSpot && CheckPeekSight(PeekSpot, Distance);

	// not the player, but their flashlight's spot (it has to be looked at for a moment, a quick sweep is fine)
	bSeesLightSpot = StalkerPawn->bNoticesLightSpots && !bCanSeePlayer && !bPlayerHidden && CheckLightSpot(PlayerPawn, LightSpotLocation);
	LightSpotTimer = bSeesLightSpot ? LightSpotTimer + DeltaSeconds : FMath::Max(LightSpotTimer - DeltaSeconds, 0.0f);

	if (bCanSeePlayer)
	{
		LastSeenTime = Now;
		LastKnownLocation = PlayerPawn->GetActorLocation();

		const ACharacter* PlayerCharacter = Cast<ACharacter>(PlayerPawn);
		const bool bCrouched = PlayerCharacter && PlayerCharacter->bIsCrouched;
		const float Range = FMath::Max(GetSightRange(bCrouched), 1.0f);

		// one look is enough up close - if the player isn't crouching in the dark
		const float InstantDistance = StalkerPawn->InstantNoticeDistance * (bInPlayerBeam ? 1.5f : PlayerVisibility);
		if (!bCrouched && Distance <= InstantDistance)
		{
			Awareness = 1.0f;
		}
		else
		{
			float NoticeTime = FMath::Lerp(StalkerPawn->MinNoticeTime, StalkerPawn->MaxNoticeTime, FMath::Clamp(Distance / Range, 0.0f, 1.0f));
			if (bCrouched)
			{
				NoticeTime /= FMath::Max(StalkerPawn->CrouchSightScale, 0.05f);
			}
			NoticeTime /= FMath::Max(PlayerVisibility, 0.05f);
			if (bInPlayerBeam)
			{
				NoticeTime *= StalkerPawn->BeamNoticeScale;
			}
			Awareness = FMath::Min(Awareness + DeltaSeconds / FMath::Max(NoticeTime, 0.05f), 1.0f);
		}

		// lit by the flashlight: at once "what's that?" - it turns and comes over
		if (bInPlayerBeam)
		{
			Awareness = FMath::Max(Awareness, StalkerPawn->InvestigateAwareness);
		}
	}
	else if (bSeesPeekingPlayer)
	{
		// a face in a crack is harder to make out than a person: slower with less of it showing
		const float Range = FMath::Max(StalkerPawn->SightRange * PlayerVisibility * PeekSpot->GetPeekExposure(), 1.0f);
		const float NoticeTime = FMath::Lerp(StalkerPawn->MinNoticeTime, StalkerPawn->MaxNoticeTime, FMath::Clamp(Distance / Range, 0.0f, 1.0f))
			/ FMath::Max(PlayerVisibility * PeekSpot->GetPeekExposure(), 0.05f);
		Awareness = FMath::Min(Awareness + DeltaSeconds / FMath::Max(NoticeTime, 0.05f), 1.0f);
	}
	else if (State != EStalkerState::Chase)
	{
		Awareness = FMath::Max(Awareness - StalkerPawn->AwarenessDecay * DeltaSeconds, 0.0f);
	}

	// it saw them get in (properly, not a glimpse far away): it knows where they are
	const bool bWasWatching = State == EStalkerState::Chase || Awareness >= StalkerPawn->InvestigateAwareness;
	if (bPlayerHidden && !bPlayerWasHidden && bWasWatching && Now - LastSeenTime <= StalkerPawn->WitnessTime && Hiding->GetSpot())
	{
		bPlayerWasHidden = bPlayerHidden;
		OnPlayerHidInSight(Hiding->GetSpot());
		return;
	}
	bPlayerWasHidden = bPlayerHidden;

	// reactions
	if (State == EStalkerState::Catching)
	{
		return;
	}

	// seen peeking out of a hiding spot: it comes to look into that one - and pulls them out once it is sure
	if (bSeesPeekingPlayer && Awareness >= StalkerPawn->InvestigateAwareness)
	{
		const bool bSure = Awareness >= 1.0f;
		const bool bAlreadyOnIt = State == EStalkerState::CheckHidingSpot && CheckSpot.Get() == PeekSpot && (bKnowsPlayerInSpot || !bSure);
		if (!bAlreadyOnIt)
		{
			CheckHidingSpot(PeekSpot, bSure);
		}
		return;
	}

	if (State == EStalkerState::Chase)
	{
		return;
	}

	// going for a spot it knows the player is in: no chase on top of that
	if (Awareness >= 1.0f && !(State == EStalkerState::CheckHidingSpot && bKnowsPlayerInSpot))
	{
		BeginChase();
		return;
	}

	// a flashlight's spot on a wall it can see (the next room, through a doorway): it comes to check
	if (bSeesLightSpot && LightSpotTimer >= StalkerPawn->LightSpotNoticeTime && CanReactToLightSpot())
	{
		LightSpotTimer = 0.0f;
		StalkerPawn->NotifyNoticedLight(LightSpotLocation);
		Investigate(LightSpotLocation, 0.6f, nullptr);
		return;
	}

	// half-seen: come over to look (not while it is pulling someone out of a spot it knows about)
	const bool bBusyWithKnownSpot = State == EStalkerState::CheckHidingSpot && bKnowsPlayerInSpot;
	const bool bAlreadyComing = State == EStalkerState::Investigate && bInvestigatingSight;
	if (bCanSeePlayer && Awareness >= StalkerPawn->InvestigateAwareness && !bBusyWithKnownSpot && !bAlreadyComing)
	{
		Investigate(LastKnownLocation, 0.5f, nullptr);
		bInvestigatingSight = true;
	}
}

bool AStalkerAIController::CheckSight(APawn* PlayerPawn, float& OutDistance) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	if (!StalkerPawn || !World || !PlayerPawn)
	{
		return false;
	}

	const FVector Eyes = StalkerPawn->GetPawnViewLocation();
	const FVector Head = PlayerPawn->GetPawnViewLocation();
	const FVector Chest = PlayerPawn->GetActorLocation();
	OutDistance = FVector::Dist(Eyes, Chest);

	const ACharacter* PlayerCharacter = Cast<ACharacter>(PlayerPawn);
	const bool bCrouched = PlayerCharacter && PlayerCharacter->bIsCrouched;
	const float Range = GetSightRange(bCrouched);

	if (OutDistance > Range)
	{
		return false;
	}

	// the cone (the body's facing), except right behind its back - or with a flashlight shining at it:
	// it notices being lit whichever way it faces
	if (OutDistance > StalkerPawn->CloseSenseRadius && !bInPlayerBeam)
	{
		const FVector ToPlayer = (Chest - Eyes).GetSafeNormal();
		const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(StalkerPawn->SightHalfAngle));
		if (FVector::DotProduct(StalkerPawn->GetActorForwardVector(), ToPlayer) < CosHalfAngle)
		{
			return false;
		}
	}

	// walls, closed doors; the player's own held items don't count
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerSight), false, StalkerPawn);
	Params.AddIgnoredActor(PlayerPawn);
	TArray<AActor*> Attached;
	PlayerPawn->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Eyes, Head, ECC_Visibility, Params))
	{
		return true;
	}

	return !World->LineTraceSingleByChannel(Hit, Eyes, Chest, ECC_Visibility, Params);
}

float AStalkerAIController::GetSightRange(bool bPlayerCrouched) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return 0.0f;
	}

	float Range = StalkerPawn->SightRange * (bPlayerCrouched ? StalkerPawn->CrouchSightScale : 1.0f) * PlayerVisibility;

	// a flashlight in its face: it sees the holder as far as the beam reaches
	if (bInPlayerBeam)
	{
		Range = FMath::Max(Range, StalkerPawn->BeamSightRange);
	}

	return FMath::Max(Range, StalkerPawn->CloseSenseRadius);
}

void AStalkerAIController::UpdatePlayerLight(APawn* PlayerPawn)
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	bInPlayerBeam = false;

	if (!StalkerPawn || !StalkerPawn->bUseLightLevel)
	{
		PlayerLightLevel = 1.0f;
		PlayerVisibility = 1.0f;
		return;
	}

	PlayerLightLevel = UHorrorLightLibrary::GetPlayerLightLevel(this);

	// a light in the hand gives the holder away, its beam in the stalker's eyes even more
	if (const ALightItem* Carried = UHorrorLightLibrary::GetCarriedLight(PlayerPawn))
	{
		PlayerLightLevel = FMath::Max(PlayerLightLevel, StalkerPawn->CarriedLightLevel);
		bInPlayerBeam = IsInBeam(Carried, PlayerPawn);
	}

	PlayerVisibility = FMath::Lerp(StalkerPawn->DarkVisibility, 1.0f, FMath::Clamp(PlayerLightLevel, 0.0f, 1.0f));
}

bool AStalkerAIController::IsInBeam(const ALightItem* Carried, const APawn* PlayerPawn) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	const USpotLightComponent* Beam = Carried ? Cast<USpotLightComponent>(Carried->GetLightComponent()) : nullptr;
	if (!StalkerPawn || !World || !Beam || !Beam->IsVisible())
	{
		return false;
	}

	// a flashlight pointed at you is seen far beyond the reach of its light: only BeamSightRange limits it
	const FVector BeamStart = Beam->GetComponentLocation();
	const FVector BeamDirection = Beam->GetDirection();
	const float CosOuter = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Beam->OuterConeAngle, 1.0f, 89.0f)));

	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerBeam), false, StalkerPawn);
	Params.AddIgnoredActor(PlayerPawn);
	TArray<AActor*> Attached;
	PlayerPawn->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	// the face or the body in the cone, nothing in between
	const FVector Targets[] = { StalkerPawn->GetPawnViewLocation(), StalkerPawn->GetActorLocation() };
	for (const FVector& Target : Targets)
	{
		if (FVector::Dist(BeamStart, Target) > StalkerPawn->BeamSightRange)
		{
			continue;
		}

		if (FVector::DotProduct(BeamDirection, (Target - BeamStart).GetSafeNormal()) < CosOuter)
		{
			continue;
		}

		if (!World->LineTraceTestByChannel(BeamStart, Target, ECC_Visibility, Params))
		{
			return true;
		}
	}

	return false;
}

bool AStalkerAIController::CheckLightSpot(APawn* PlayerPawn, FVector& OutSpot) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	const ALightItem* Carried = UHorrorLightLibrary::GetCarriedLight(PlayerPawn);
	const USpotLightComponent* Beam = Carried ? Cast<USpotLightComponent>(Carried->GetLightComponent()) : nullptr;
	if (!StalkerPawn || !World || !Beam || !Beam->IsVisible())
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerLightSpot), false);
	Params.AddIgnoredActor(PlayerPawn);
	TArray<AActor*> Attached;
	PlayerPawn->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	// where the beam lands (within the reach of its light)
	const FVector BeamStart = Beam->GetComponentLocation();
	FHitResult BeamHit;
	if (!World->LineTraceSingleByChannel(BeamHit, BeamStart, BeamStart + Beam->GetDirection() * Beam->AttenuationRadius, ECC_Visibility, Params))
	{
		return false;
	}

	// the beam on itself is the "in beam" case
	if (BeamHit.GetActor() == StalkerPawn)
	{
		return false;
	}

	const FVector Spot = BeamHit.ImpactPoint + BeamHit.ImpactNormal * 5.0f;
	const FVector Eyes = StalkerPawn->GetPawnViewLocation();

	// in front of it and close enough
	if (FVector::Dist(Eyes, Spot) > StalkerPawn->LightSpotSightRange)
	{
		return false;
	}

	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(StalkerPawn->SightHalfAngle));
	if (FVector::DotProduct(StalkerPawn->GetActorForwardVector(), (Spot - Eyes).GetSafeNormal()) < CosHalfAngle)
	{
		return false;
	}

	// nothing between its eyes and the spot
	Params.AddIgnoredActor(StalkerPawn);
	if (World->LineTraceTestByChannel(Eyes, Spot, ECC_Visibility, Params))
	{
		return false;
	}

	// in a lit room a flashlight spot doesn't stand out
	if (UHorrorLightLibrary::GetLightLevelAt(this, Spot, PlayerPawn) > StalkerPawn->LightSpotMaxLightLevel)
	{
		return false;
	}

	OutSpot = BeamHit.ImpactPoint;
	return true;
}

bool AStalkerAIController::CheckPeekSight(AHidingSpot* Spot, float& OutDistance) const
{
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	const float Exposure = Spot ? Spot->GetPeekExposure() : 0.0f;
	if (!StalkerPawn || !World || Exposure <= 0.0f)
	{
		return false;
	}

	const FVector Face = Spot->GetHideCamera()->GetComponentLocation();
	const FVector Eyes = StalkerPawn->GetPawnViewLocation();
	OutDistance = FVector::Dist(Eyes, Face);

	// the less shows, the closer it has to be
	if (OutDistance > StalkerPawn->SightRange * PlayerVisibility * Exposure)
	{
		return false;
	}

	// in its view cone (or right next to it)
	const FVector ToFace = (Face - Eyes).GetSafeNormal();
	if (OutDistance > StalkerPawn->CloseSenseRadius
		&& FVector::DotProduct(StalkerPawn->GetActorForwardVector(), ToFace) < FMath::Cos(FMath::DegreesToRadians(StalkerPawn->SightHalfAngle)))
	{
		return false;
	}

	// if you can see it, it can see you: the peeking face has to look out its way
	if (FVector::DotProduct(Spot->GetHideCamera()->GetForwardVector(), -ToFace) < FMath::Cos(FMath::DegreesToRadians(75.0f)))
	{
		return false;
	}

	// nothing else in between (the furniture itself is the hiding place, not a wall)
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerPeekSight), false, StalkerPawn);
	Params.AddIgnoredActor(Spot);
	if (APawn* PlayerPawn = GetPlayerPawn())
	{
		Params.AddIgnoredActor(PlayerPawn);
		TArray<AActor*> Attached;
		PlayerPawn->GetAttachedActors(Attached, true, true);
		Params.AddIgnoredActors(Attached);
	}

	return !World->LineTraceTestByChannel(Eyes, Face, ECC_Visibility, Params);
}

bool AStalkerAIController::CanReactToLightSpot() const
{
	switch (State)
	{
	case EStalkerState::Idle:
	case EStalkerState::Patrol:
	case EStalkerState::Search:
	case EStalkerState::ScriptedMove:
		return true;

	case EStalkerState::Investigate:
		// already going to look at something: only a fresh lead after a while
		return !bInvestigatingSight && GetWorld()->GetTimeSeconds() - InvestigateStartTime > 3.0f
			&& FVector::DistSquared(InvestigateLocation, LightSpotLocation) > FMath::Square(300.0f);

	default:
		return false;
	}
}

void AStalkerAIController::OnPlayerHidInSight(AHidingSpot* Spot)
{
	CheckHidingSpot(Spot, true);
}

void AStalkerAIController::BeginChase()
{
	StopLookingAround();
	bInvestigatingSight = false;
	SuspectSpot.Reset();
	SetState(EStalkerState::Chase);

	// start moving at once (TickChase keeps it up to date)
	if (const AStalkerCharacter* StalkerPawn = Stalker.Get())
	{
		if (!StartMove(LastKnownLocation, StalkerPawn->ChaseSpeed, 60.0f))
		{
			MoveResult = EMoveResult::Failed;
		}
	}
}

void AStalkerAIController::HandleNoise(FVector Location, float Loudness, AActor* NoiseInstigator, FName Tag)
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	if (!StalkerPawn || !World || !HasSenses() || NoiseInstigator == StalkerPawn)
	{
		return;
	}

	// its own doors
	if (ADoorActor* Door = Cast<ADoorActor>(NoiseInstigator))
	{
		if (const float* OpenedAt = DoorsOpenedAt.Find(TWeakObjectPtr<ADoorActor>(Door)); OpenedAt && World->GetTimeSeconds() - *OpenedAt < StalkerPrivate::OwnDoorNoiseTime)
		{
			return;
		}
	}

	const FVector Ears = StalkerPawn->GetPawnViewLocation();
	const float Distance = FVector::Dist(Ears, Location);
	float Range = StalkerPawn->HearingRange * Loudness;
	if (Distance > Range)
	{
		return;
	}

	// muffled by walls
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StalkerHearing), false, StalkerPawn);
	if (NoiseInstigator)
	{
		Params.AddIgnoredActor(NoiseInstigator);
	}
	if (APawn* PlayerPawn = GetPlayerPawn())
	{
		Params.AddIgnoredActor(PlayerPawn);
	}

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Ears, Location + FVector(0.0f, 0.0f, 30.0f), ECC_Visibility, Params))
	{
		Range *= StalkerPawn->WallHearingScale;
		if (Distance > Range)
		{
			return;
		}
	}

	OnNoiseHeard(Location, Loudness, NoiseInstigator, Tag);
}

void AStalkerAIController::OnNoiseHeard(const FVector& Location, float Loudness, AActor* NoiseInstigator, FName Tag)
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	if (!StalkerPawn)
	{
		return;
	}

	StalkerPawn->NotifyNoiseHeard(Location, Loudness, Tag);

	// the held breath ran out: it knows exactly where
	if (Tag == StalkerPrivate::NAME_Gasp)
	{
		if (const UHidingComponent* Hiding = GetPlayerHiding(); Hiding && Hiding->GetSpot())
		{
			CheckHidingSpot(Hiding->GetSpot(), true);
			return;
		}
	}

	AHidingSpot* NoisySpot = Tag == StalkerPrivate::NAME_Hiding ? Cast<AHidingSpot>(NoiseInstigator) : nullptr;

	switch (State)
	{
	case EStalkerState::Chase:
		// out of sight: noises tell it where to run
		if (!bCanSeePlayer)
		{
			if (NoisySpot)
			{
				SuspectSpot = NoisySpot;
				LastKnownLocation = NoisySpot->GetInspectLocation();
			}
			else if (NoiseInstigator == GetPlayerPawn())
			{
				LastKnownLocation = Location;
			}
		}
		return;

	case EStalkerState::CheckHidingSpot:
		// a closer clue than the spot it is checking
		if (bKnowsPlayerInSpot || CheckPhase != ECheckPhase::Approach || NoisySpot == CheckSpot.Get())
		{
			return;
		}
		break;

	case EStalkerState::Investigate:
		// already on its way to something as loud or louder
		if (Loudness < InvestigateLoudness * 0.8f && GetWorld()->GetTimeSeconds() - InvestigateStartTime < 4.0f)
		{
			return;
		}
		break;

	default:
		break;
	}

	Investigate(Location, Loudness, NoisySpot);
}

// ---------------------------------------------------------------- catch

void AStalkerAIController::CatchPlayer(AHidingSpot* FromSpot)
{
	AStalkerCharacter* StalkerPawn = Stalker.Get();
	APawn* PlayerPawn = GetPlayerPawn();
	if (!StalkerPawn || !PlayerPawn || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return;
	}

	StopMove();
	StopLookingAround();
	bSpotDoorsOpen = false; // the doors fly open now, they stay that way
	SetState(EStalkerState::Catching);

	const FVector Head = StalkerPawn->GetMesh() && StalkerPawn->GetMesh()->DoesSocketExist(StalkerPawn->HeadSocket)
		? StalkerPawn->GetMesh()->GetSocketLocation(StalkerPawn->HeadSocket)
		: StalkerPawn->GetPawnViewLocation();

	// controls off for good: the game is about to end
	if (USceneControlComponent* SceneControl = USceneControlComponent::GetSceneControl(this))
	{
		SceneControl->LockControls(true, true, true);
	}

	UHidingComponent* Hiding = PlayerPawn->FindComponentByClass<UHidingComponent>();
	const bool bWasHidden = FromSpot && Hiding && Hiding->IsHidden();

	if (bWasHidden)
	{
		// the doors fly open, the player's view inside snaps to its face
		const FVector Camera = FromSpot->GetHideCamera()->GetComponentLocation();
		SetFocalPoint(Camera, EAIFocusPriority::Gameplay);
		FromSpot->OpenWide();
		Hiding->SetCaught(Head);
	}
	else
	{
		SetFocus(PlayerPawn, EAIFocusPriority::Gameplay);
		const FVector ToPlayer = PlayerPawn->GetActorLocation() - StalkerPawn->GetActorLocation();
		StalkerPawn->SetActorRotation(FRotator(0.0f, ToPlayer.Rotation().Yaw, 0.0f));
		UHorrorCameraLibrary::ForceLookAtComponent(this, StalkerPawn->GetMesh(), StalkerPawn->HeadSocket, 0.12f, 10.0f, true);
	}

	if (StalkerPawn->JumpscareSound)
	{
		UGameplayStatics::PlaySound2D(this, StalkerPawn->JumpscareSound);
	}

	if (StalkerPawn->JumpscareShake)
	{
		UHorrorCameraLibrary::PlayCameraShake(this, StalkerPawn->JumpscareShake, StalkerPawn->JumpscareShakeScale);
	}

	if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
	{
		Fear->AddFear(StalkerPawn->CatchFear);
	}

	StalkerPawn->NotifyCaughtPlayer(bWasHidden);

	if (StalkerPawn->bGameOverOnCatch)
	{
		const FText Message = StalkerPawn->GameOverText;
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Message]()
		{
			UHorrorGameFlowLibrary::GameOver(this, Message);
		}), FMath::Max(StalkerPawn->GameOverDelay, 0.01f), false);
	}
}

// ---------------------------------------------------------------- debug

void AStalkerAIController::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	const AStalkerCharacter* StalkerPawn = Stalker.Get();
	const UWorld* World = GetWorld();
	if (!StalkerPawn || !World)
	{
		return;
	}

	const FVector Eyes = StalkerPawn->GetPawnViewLocation();
	const FColor Color = State == EStalkerState::Chase ? FColor::Red
		: (Awareness > 0.0f ? FColor::MakeRedToGreenColorFromScalar(1.0f - Awareness) : FColor::Green);

	DrawDebugCone(World, Eyes, StalkerPawn->GetActorForwardVector(), GetSightRange(false),
		FMath::DegreesToRadians(StalkerPawn->SightHalfAngle), FMath::DegreesToRadians(20.0f), 12, Color, false, -1.0f, 0, 0.5f);
	DrawDebugSphere(World, StalkerPawn->GetActorLocation(), StalkerPawn->CloseSenseRadius, 12, FColor(80, 80, 80));

	const FString Text = FString::Printf(TEXT("%s [%s]  aware %.2f%s\nplayer light %.2f  vis %.2f%s"),
		*StaticEnum<EStalkerState>()->GetNameStringByValue(static_cast<int64>(State)),
		*StaticEnum<EStalkerIntelligence>()->GetNameStringByValue(static_cast<int64>(StalkerPawn->GetEffectiveIntelligence())),
		Awareness, bCanSeePlayer ? TEXT("  SEES") : TEXT(""),
		PlayerLightLevel, PlayerVisibility, bInPlayerBeam ? TEXT("  IN BEAM") : (bSeesPeekingPlayer ? TEXT("  SEES PEEK") : TEXT("")));
	DrawDebugString(World, Eyes + FVector(0.0f, 0.0f, 40.0f), Text, nullptr, Color, 0.0f, true);

	if (MoveResult == EMoveResult::Moving)
	{
		DrawDebugLine(World, StalkerPawn->GetActorLocation(), MoveGoalActor.IsValid() ? MoveGoalActor->GetActorLocation() : MoveGoal, FColor::Cyan);
	}

	if (State == EStalkerState::Search || State == EStalkerState::Chase)
	{
		DrawDebugSphere(World, LastKnownLocation, 20.0f, 8, FColor::Red);
	}

	// the flashlight spot it is looking at (yellow -> orange as it notices)
	if (bSeesLightSpot)
	{
		const float Notice = FMath::Clamp(LightSpotTimer / FMath::Max(StalkerPawn->LightSpotNoticeTime, 0.01f), 0.0f, 1.0f);
		DrawDebugSphere(World, LightSpotLocation, 25.0f, 8, FColor(255, static_cast<uint8>(255 - 120 * Notice), 0));
		DrawDebugLine(World, Eyes, LightSpotLocation, FColor(255, 200, 0));
	}

	if (State == EStalkerState::Search)
	{
		DrawDebugCircle(World, SearchCenter, SearchAreaRadius, 32, FColor::Yellow, false, -1.0f, 0, 0.0f, FVector::ForwardVector, FVector::RightVector, false);
	}

	if (const AStalkerRoute* CurrentRoute = Route.Get())
	{
		CurrentRoute->DrawRoute(0.0f);
	}
#endif
}

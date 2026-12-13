// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorNPCController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "DoorActor.h"
#include "HorrorGameFlow.h"
#include "HorrorNPC.h"
#include "StalkerRoute.h"

namespace HorrorNPCPrivate
{
	/** Doors ahead are looked for this often while moving */
	constexpr float DoorCheckInterval = 0.15f;

	/** No progress for this long while moving = stuck, the move fails */
	constexpr float StuckTime = 2.5f;
}

AHorrorNPCController::AHorrorNPCController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

// ---------------------------------------------------------------- possession

void AHorrorNPCController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	NPC = Cast<AHorrorNPC>(InPawn);
	AHorrorNPC* NPCPawn = NPC.Get();
	if (!NPCPawn)
	{
		return;
	}

	SetControlRotation(NPCPawn->GetActorRotation());

	// a save was applied before this controller existed
	if (NPCPawn->ConsumePendingRestore())
	{
		RestoreSaveState(NPCPawn->GetSaveState());
		return;
	}

	if (AStalkerRoute* StartRoute = NPCPawn->StartRoute; StartRoute && StartRoute->GetNumPoints() > 0)
	{
		FollowRoute(StartRoute, true);
	}
	else
	{
		StandStill();
	}
}

void AHorrorNPCController::OnUnPossess()
{
	NPC.Reset();
	Super::OnUnPossess();
}

// ---------------------------------------------------------------- commands

void AHorrorNPCController::FollowRoute(AStalkerRoute* NewRoute, bool bStartAtNearest)
{
	Route = NewRoute;
	RouteDirection = 1;
	RouteFailures = 0;
	PreviousRouteIndex = INDEX_NONE;
	bWaiting = false;
	bLookingAround = false;

	if (!NewRoute || NewRoute->GetNumPoints() == 0 || !GetPawn())
	{
		StandStill();
		return;
	}

	RouteIndex = bStartAtNearest ? NewRoute->FindNearestPoint(GetPawn()->GetActorLocation()) : 0;
	SetState(EHorrorNPCState::Route);
	MoveToRoutePoint();
}

void AHorrorNPCController::GoTo(const FVector& Location, EStalkerPace Pace)
{
	MovePace = Pace;
	bLookingAround = false;
	SetState(EHorrorNPCState::GoTo);

	if (!StartMove(Location, GetPaceSpeed(Pace), 50.0f))
	{
		// no way there: report it anyway so a script waiting on it goes on
		MoveGoal = Location;
		StandStill();
		if (AHorrorNPC* NPCPawn = NPC.Get())
		{
			NPCPawn->NotifyArrived();
		}
	}
}

void AHorrorNPCController::LeaveTo(const FVector& Location, bool bInHideOnArrival)
{
	bHideOnArrival = bInHideOnArrival;
	MovePace = EStalkerPace::Walk;
	bLookingAround = false;
	SetState(EHorrorNPCState::Leaving);

	if (!StartMove(Location, GetPaceSpeed(EStalkerPace::Walk), 60.0f))
	{
		MoveGoal = Location;
		MoveResult = EMoveResult::Failed;
	}
}

void AHorrorNPCController::StandStill()
{
	StopMove();
	bWaiting = false;
	bLookingAround = false;
	SetState(EHorrorNPCState::Idle);
}

void AHorrorNPCController::BeginTalk(AActor* TalkPartner)
{
	if (State != EHorrorNPCState::Talking)
	{
		StateBeforeTalk = State;
	}

	TalkTarget = TalkPartner;

	// keep the goal: EndTalk walks on to it
	MoveResult = EMoveResult::None;
	DoorPauseTimer = 0.0f;
	StopMovement();

	bLookingAround = false;
	SetState(EHorrorNPCState::Talking);
}

void AHorrorNPCController::EndTalk()
{
	if (State != EHorrorNPCState::Talking)
	{
		return;
	}

	TalkTarget.Reset();

	switch (StateBeforeTalk)
	{
	case EHorrorNPCState::Route:
		if (Route.IsValid())
		{
			// on to the point it was walking to, or the next one if it was standing at a stop
			SetState(EHorrorNPCState::Route);
			if (bWaiting)
			{
				return;
			}
			MoveToRoutePoint();
			return;
		}
		StandStill();
		return;

	case EHorrorNPCState::GoTo:
		GoTo(MoveGoal, MovePace);
		return;

	case EHorrorNPCState::Leaving:
		LeaveTo(MoveGoal, bHideOnArrival);
		return;

	default:
		StandStill();
		return;
	}
}

void AHorrorNPCController::SetFacing(AActor* FaceActor, const FVector& FacePoint, bool bFacePoint)
{
	FacingActor = FaceActor;
	FacingPoint = FacePoint;
	bHasFacingPoint = bFacePoint;
}

bool AHorrorNPCController::IsStanding() const
{
	switch (State)
	{
	case EHorrorNPCState::Idle:
	case EHorrorNPCState::Talking:
		return true;
	case EHorrorNPCState::Route:
		return bWaiting;
	default:
		return false;
	}
}

// ---------------------------------------------------------------- save

void AHorrorNPCController::CaptureSaveState(FHorrorNPCSaveState& Out) const
{
	Out.State = State == EHorrorNPCState::Talking ? StateBeforeTalk : State;
	Out.Route = Route.Get();
	Out.RouteIndex = RouteIndex;
	Out.PreviousRouteIndex = PreviousRouteIndex;
	Out.RouteDirection = RouteDirection;
	Out.MoveGoal = MoveGoal;
	Out.MovePace = MovePace;
	Out.bHideOnArrival = bHideOnArrival;
}

void AHorrorNPCController::RestoreSaveState(const FHorrorNPCSaveState& In)
{
	AHorrorNPC* NPCPawn = NPC.Get();
	if (!NPCPawn)
	{
		return;
	}

	// whatever it was doing in this world before the load (a restore can come into a running level)
	StopMove();
	bWaiting = false;
	bLookingAround = false;
	TalkTarget.Reset();
	Route = In.Route;

	switch (In.State)
	{
	case EHorrorNPCState::GoTo:
		GoTo(In.MoveGoal, In.MovePace);
		return;

	case EHorrorNPCState::Leaving:
		LeaveTo(In.MoveGoal, In.bHideOnArrival);
		return;

	case EHorrorNPCState::Route:
		break;

	default:
		StandStill();
		return;
	}

	const AStalkerRoute* CurrentRoute = Route.Get();
	if (!CurrentRoute || CurrentRoute->GetNumPoints() == 0)
	{
		StandStill();
		return;
	}

	const int32 NumPoints = CurrentRoute->GetNumPoints();
	RouteIndex = In.RouteIndex >= 0 && In.RouteIndex < NumPoints ? In.RouteIndex : CurrentRoute->FindNearestPoint(NPCPawn->GetActorLocation());
	PreviousRouteIndex = In.PreviousRouteIndex >= 0 && In.PreviousRouteIndex < NumPoints ? In.PreviousRouteIndex : INDEX_NONE;
	RouteDirection = In.RouteDirection >= 0 ? 1 : -1;
	RouteFailures = 0;

	SetState(EHorrorNPCState::Route);
	MoveToRoutePoint();
}

// ---------------------------------------------------------------- state

void AHorrorNPCController::SetState(EHorrorNPCState NewState)
{
	State = NewState;
}

// ---------------------------------------------------------------- tick

void AHorrorNPCController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!NPC.IsValid())
	{
		return;
	}

	// the game is over: everyone stops where they are
	if (UHorrorGameFlowLibrary::IsGameOver(this))
	{
		if (MoveResult == EMoveResult::Moving)
		{
			StopMove();
		}
		return;
	}

	UpdateMovement(DeltaSeconds);

	switch (State)
	{
	case EHorrorNPCState::Route:
		TickRoute(DeltaSeconds);
		break;
	case EHorrorNPCState::GoTo:
		TickGoTo();
		break;
	case EHorrorNPCState::Leaving:
		TickLeaving();
		break;
	default:
		break;
	}

	UpdateFacing(DeltaSeconds);
}

void AHorrorNPCController::TickRoute(float DeltaSeconds)
{
	AStalkerRoute* CurrentRoute = Route.Get();
	if (!CurrentRoute)
	{
		StandStill();
		return;
	}

	if (bWaiting)
	{
		WaitTimer -= DeltaSeconds;
		if (WaitTimer > 0.0f)
		{
			return;
		}

		bWaiting = false;
		bLookingAround = false;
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
				bLookingAround = bLook;
				LookTimer = 0.3f;
				LookBaseYaw = GetPawn() ? GetPawn()->GetActorRotation().Yaw : 0.0f;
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

	const int32 Next = CurrentRoute->GetNextPoint(RouteIndex, PreviousRouteIndex, RouteDirection);
	if (Next == INDEX_NONE)
	{
		Route.Reset();
		StandStill();
		if (AHorrorNPC* NPCPawn = NPC.Get())
		{
			NPCPawn->NotifyRouteFinished();
		}
		return;
	}

	PreviousRouteIndex = RouteIndex;
	RouteIndex = Next;
	MoveToRoutePoint();
}

void AHorrorNPCController::MoveToRoutePoint()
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

void AHorrorNPCController::TickGoTo()
{
	if (ConsumeMoveResult() == EMoveResult::None)
	{
		return;
	}

	StandStill();
	if (AHorrorNPC* NPCPawn = NPC.Get())
	{
		NPCPawn->NotifyArrived();
	}
}

void AHorrorNPCController::TickLeaving()
{
	if (ConsumeMoveResult() == EMoveResult::None)
	{
		return;
	}

	AHorrorNPC* NPCPawn = NPC.Get();
	StandStill();

	if (NPCPawn)
	{
		if (bHideOnArrival)
		{
			NPCPawn->SetPresent(false);
		}
		NPCPawn->NotifyArrived();
	}
}

// ---------------------------------------------------------------- facing

void AHorrorNPCController::UpdateFacing(float DeltaSeconds)
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}

	// walking: the path decides where it faces
	if (!IsStanding())
	{
		if (bFocusSet)
		{
			ClearFocus(EAIFocusPriority::Gameplay);
			bFocusSet = false;
		}
		return;
	}

	if (State == EHorrorNPCState::Talking)
	{
		if (AActor* Partner = TalkTarget.Get())
		{
			SetFocus(Partner, EAIFocusPriority::Gameplay);
			bFocusSet = true;
			return;
		}
	}

	if (AActor* FaceActor = FacingActor.Get())
	{
		SetFocus(FaceActor, EAIFocusPriority::Gameplay);
		bFocusSet = true;
		return;
	}

	if (bHasFacingPoint)
	{
		SetFocalPoint(FacingPoint, EAIFocusPriority::Gameplay);
		bFocusSet = true;
		return;
	}

	// a route stop with looking around: a glance somewhere within ±80 degrees of where it stopped
	if (bLookingAround)
	{
		LookTimer -= DeltaSeconds;
		if (LookTimer <= 0.0f)
		{
			LookTimer = FMath::FRandRange(0.9f, 1.8f);
			const float Yaw = LookBaseYaw + FMath::FRandRange(-80.0f, 80.0f);
			GlancePoint = MyPawn->GetPawnViewLocation() + FRotator(0.0f, Yaw, 0.0f).Vector() * 300.0f;
		}
		SetFocalPoint(GlancePoint, EAIFocusPriority::Gameplay);
		bFocusSet = true;
		return;
	}

	if (bFocusSet)
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		bFocusSet = false;
	}
}

// ---------------------------------------------------------------- movement

float AHorrorNPCController::GetPaceSpeed(EStalkerPace Pace) const
{
	const AHorrorNPC* NPCPawn = NPC.Get();
	if (!NPCPawn)
	{
		return 140.0f;
	}

	switch (Pace)
	{
	case EStalkerPace::Hurry:
		return NPCPawn->HurrySpeed;
	case EStalkerPace::Run:
		return NPCPawn->RunSpeed;
	default:
		return NPCPawn->WalkSpeed;
	}
}

bool AHorrorNPCController::StartMove(const FVector& Goal, float Speed, float AcceptanceRadius)
{
	if (const AHorrorNPC* NPCPawn = NPC.Get())
	{
		NPCPawn->GetCharacterMovement()->MaxWalkSpeed = Speed;
	}

	if (bFocusSet)
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		bFocusSet = false;
	}

	MoveGoal = Goal;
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

void AHorrorNPCController::StopMove()
{
	// clear first: StopMovement reports an aborted move
	MoveResult = EMoveResult::None;
	DoorPauseTimer = 0.0f;
	StopMovement();
}

void AHorrorNPCController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	// replaced by a new move or stopped on purpose: not an arrival
	if (MoveResult != EMoveResult::Moving || Result.IsInterrupted())
	{
		return;
	}

	MoveResult = Result.IsSuccess() ? EMoveResult::Arrived : EMoveResult::Failed;
}

AHorrorNPCController::EMoveResult AHorrorNPCController::ConsumeMoveResult()
{
	if (MoveResult == EMoveResult::Arrived || MoveResult == EMoveResult::Failed)
	{
		const EMoveResult Result = MoveResult;
		MoveResult = EMoveResult::None;
		return Result;
	}

	return EMoveResult::None;
}

void AHorrorNPCController::UpdateMovement(float DeltaSeconds)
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
		DoorCheckTimer = HorrorNPCPrivate::DoorCheckInterval;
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
	else if (StuckTimer > HorrorNPCPrivate::StuckTime)
	{
		StopMove();
		MoveResult = EMoveResult::Failed;
	}
}

void AHorrorNPCController::CheckDoorAhead()
{
	AHorrorNPC* NPCPawn = NPC.Get();
	UWorld* MyWorld = GetWorld();
	if (!NPCPawn || !MyWorld)
	{
		return;
	}

	const float Radius = NPCPawn->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Start = NPCPawn->GetActorLocation();
	const FVector End = Start + NPCPawn->GetActorForwardVector() * (Radius + 110.0f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorNPCDoorCheck), false, NPCPawn);
	if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		Params.AddIgnoredActor(PlayerPawn);
	}

	FHitResult Hit;
	if (!MyWorld->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(20.0f), Params))
	{
		return;
	}

	// shut, ajar or closing; one already swinging open is left alone
	ADoorActor* Door = Cast<ADoorActor>(Hit.GetActor());
	if (!Door || (Door->IsOpen() && (Door->IsMoving() || Door->GetOpenAlpha() > 0.7f)))
	{
		return;
	}

	// a person tries the handle once, then gives up on that way
	if (Door->IsBolted() || Door->IsLocked() || !NPCPawn->bOpensDoors)
	{
		if (Door->IsBolted() || Door->IsLocked())
		{
			Door->Rattle(NPCPawn);
		}
		StopMove();
		MoveResult = EMoveResult::Failed;
		NPCPawn->NotifyDoorBlocked(Door);
		return;
	}

	Door->OpenTo(1.0f, -1.0f, NPCPawn);
	PauseMove(GetCurrentMoveRequestID());
	DoorPauseTimer = 0.6f;
}

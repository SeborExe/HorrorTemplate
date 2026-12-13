// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "HorrorNPCTypes.h"
#include "HorrorNPCController.generated.h"

class AHorrorNPC;
class AStalkerRoute;
struct FHorrorNPCSaveState;

/**
 *  The brain of a non-hostile character (AHorrorNPC): a small state machine in C++ (EHorrorNPCState).
 *  Possesses the NPC automatically; the NPC's script commands call into it. No senses, no chase - only moving
 *  (NavMesh, doors on the way opened like the stalker does, locked / bolted ones stop it), routes with stops
 *  and glances around, and facing: while standing, the body turns to what the NPC wants to face (the player,
 *  a point), while walking the path decides.
 */
UCLASS()
class HORRORTEMPLATE_API AHorrorNPCController : public AAIController
{
	GENERATED_BODY()

public:

	AHorrorNPCController();

	// commands (from AHorrorNPC)
	void FollowRoute(AStalkerRoute* NewRoute, bool bStartAtNearest);
	void GoTo(const FVector& Location, EStalkerPace Pace);
	void LeaveTo(const FVector& Location, bool bInHideOnArrival);
	void StandStill();

	/** Stops where it is and faces TalkPartner until EndTalk; then goes on with what it was doing */
	void BeginTalk(AActor* TalkPartner);
	void EndTalk();

	/**
	 *  What the body faces while standing (the NPC decides it 10 times a second): an actor, else a point;
	 *  neither = no turning (glances around at route stops still happen)
	 */
	void SetFacing(AActor* FaceActor, const FVector& FacePoint, bool bFacePoint);

	EHorrorNPCState GetNPCState() const { return State; }

	/** Not walking (standing, waiting at a route point, talking) */
	bool IsStanding() const;

	/** Writes what a save keeps (AHorrorNPC::OnPreSave) */
	void CaptureSaveState(FHorrorNPCSaveState& Out) const;

	/** Puts it back after a load: Go To / Leave To go on, a route continues from the saved point */
	void RestoreSaveState(const FHorrorNPCSaveState& In);

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

protected:

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:

	enum class EMoveResult : uint8 { None, Moving, Arrived, Failed };

	void SetState(EHorrorNPCState NewState);

	void TickRoute(float DeltaSeconds);
	void TickGoTo();
	void TickLeaving();

	/** Turns the body (standing) or lets the path do it (walking) */
	void UpdateFacing(float DeltaSeconds);

	// ---------- movement (same approach as AStalkerAIController)

	bool StartMove(const FVector& Goal, float Speed, float AcceptanceRadius = 50.0f);
	void StopMove();
	EMoveResult ConsumeMoveResult();
	float GetPaceSpeed(EStalkerPace Pace) const;
	void UpdateMovement(float DeltaSeconds);
	void CheckDoorAhead();
	void MoveToRoutePoint();

	TWeakObjectPtr<AHorrorNPC> NPC;

	EHorrorNPCState State = EHorrorNPCState::Idle;

	/** What it was doing when a talk started */
	EHorrorNPCState StateBeforeTalk = EHorrorNPCState::Idle;
	TWeakObjectPtr<AActor> TalkTarget;

	// movement
	EMoveResult MoveResult = EMoveResult::None;
	FVector MoveGoal = FVector::ZeroVector;
	EStalkerPace MovePace = EStalkerPace::Walk;
	FVector StuckCheckLocation = FVector::ZeroVector;
	float StuckTimer = 0.0f;
	float DoorCheckTimer = 0.0f;
	float DoorPauseTimer = 0.0f;
	bool bHideOnArrival = false;

	// route
	TWeakObjectPtr<AStalkerRoute> Route;
	int32 RouteIndex = INDEX_NONE;
	int32 PreviousRouteIndex = INDEX_NONE;
	int32 RouteDirection = 1;
	int32 RouteFailures = 0;
	float WaitTimer = 0.0f;
	bool bWaiting = false;

	// glancing around at a route stop
	bool bLookingAround = false;
	float LookTimer = 0.0f;
	float LookBaseYaw = 0.0f;
	FVector GlancePoint = FVector::ZeroVector;

	// facing chosen by the NPC
	TWeakObjectPtr<AActor> FacingActor;
	FVector FacingPoint = FVector::ZeroVector;
	bool bHasFacingPoint = false;

	/** Gameplay focus is set by this controller (cleared when walking) */
	bool bFocusSet = false;
};

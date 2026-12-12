// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "StalkerTypes.h"
#include "StalkerAIController.generated.h"

class ADoorActor;
class AHidingSpot;
class ALightItem;
class AStalkerCharacter;
class AStalkerRoute;
class UHidingComponent;
struct FStalkerSaveState;

/**
 *  The stalker's brain: a small state machine in C++ (EStalkerState). Possesses AStalkerCharacter
 *  automatically; the character's settings drive it and the character's script commands call into it.
 *
 *  Every state that moves uses MoveToLocation on the NavMesh; arrival / failure is handled in Tick. Doors on
 *  the way are opened on the go (the door leaves don't block the NavMesh). Senses update 10 times a second.
 *  See AStalkerCharacter for the behaviour as a whole.
 */
UCLASS()
class HORRORTEMPLATE_API AStalkerAIController : public AAIController
{
	GENERATED_BODY()

public:

	AStalkerAIController();

	// commands (from AStalkerCharacter)
	void Activate();
	void Deactivate(bool bHide);
	void AppearAt(bool bActivate);
	void FollowRoute(AStalkerRoute* NewRoute, bool bStartAtNearest);
	void GoTo(const FVector& Location, EStalkerPace Pace, bool bIgnorePlayer);
	void Investigate(const FVector& Location, float Loudness, AHidingSpot* InSuspectSpot);
	void SearchArea(const FVector& Center, float Radius, float Duration, EStalkerPace Pace);
	void CheckHidingSpot(AHidingSpot* Spot, bool bKnowsPlayerInside);
	void StartChase();
	void LeaveTo(const FVector& Location, bool bInHideOnArrival);
	void StandStill();

	/** Writes what a save keeps (AStalkerCharacter::OnPreSave) */
	void CaptureSaveState(FStalkerSaveState& Out) const;

	/**
	 *  Puts it back after a load, calmed down: Dormant stays Dormant, Go To / Leave To go on, everything else
	 *  walks the route from the saved point (or stands). Blind and deaf for the stalker's PostLoadGraceTime
	 */
	void RestoreSaveState(const FStalkerSaveState& In);

	EStalkerState GetStalkerState() const { return State; }
	bool CanSeePlayer() const { return bCanSeePlayer; }
	float GetAwareness() const { return Awareness; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

protected:

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Bound to UHorrorNoiseSubsystem::OnNoise */
	UFUNCTION()
	void HandleNoise(FVector Location, float Loudness, AActor* NoiseInstigator, FName Tag);

private:

	enum class EMoveResult : uint8 { None, Moving, Arrived, Failed };

	// ---------- state

	void SetState(EStalkerState NewState);

	/** The route if it has one, else standing */
	void ReturnToDefault();

	/** Senses work in this state */
	bool HasSenses() const;

	// ---------- per-state ticks

	void TickPatrol(float DeltaSeconds);
	void TickScriptedMove();
	void TickInvestigate(float DeltaSeconds);
	void TickChase();
	void TickSearch(float DeltaSeconds);
	void TickCheckSpot(float DeltaSeconds);
	void TickLeaving();

	// ---------- movement

	/** Starts a move; false when there is no way there */
	bool StartMove(const FVector& Goal, float Speed, float AcceptanceRadius = 50.0f);
	bool StartMoveToActor(AActor* Goal, float Speed, float AcceptanceRadius);
	void StopMove();

	/** Arrived / Failed once, then None */
	EMoveResult ConsumeMoveResult();

	float GetPaceSpeed(EStalkerPace Pace) const;

	/** Stuck detection + doors on the way */
	void UpdateMovement(float DeltaSeconds);

	/** Opens a closed door just ahead, or reacts to a bolted one */
	void CheckDoorAhead();

	/** Starts walking to the current route point */
	void MoveToRoutePoint();

	// ---------- looking around while standing

	void StartLookingAround(float Duration);
	void UpdateLookAround(float DeltaSeconds);
	void StopLookingAround();

	// ---------- senses

	void UpdateSenses(float DeltaSeconds);

	/** Line of sight + view cone to the player. OutDistance: eyes to the player's chest */
	bool CheckSight(APawn* PlayerPawn, float& OutDistance) const;

	/** Sight range for the player now: crouching, light level, a flashlight beam in its face */
	float GetSightRange(bool bPlayerCrouched) const;

	/** PlayerLightLevel / PlayerVisibility / bInPlayerBeam */
	void UpdatePlayerLight(APawn* PlayerPawn);

	/** The carried light is a spot light shining into the stalker's eyes */
	bool IsInBeam(const ALightItem* Carried, const APawn* PlayerPawn) const;

	/** It sees where the player's flashlight beam lands (in its cone, in range, in a dark place) */
	bool CheckLightSpot(APawn* PlayerPawn, FVector& OutSpot) const;

	/** The player peeks out of Spot and the stalker can see the face (exposure, range, cones, line of sight) */
	bool CheckPeekSight(AHidingSpot* Spot, float& OutDistance) const;

	/** The current state lets it go and check a light spot */
	bool CanReactToLightSpot() const;

	/** The player was seen just before they hid in Spot */
	void OnPlayerHidInSight(AHidingSpot* Spot);

	void BeginChase();

	/** A noise got through the hearing checks */
	void OnNoiseHeard(const FVector& Location, float Loudness, AActor* NoiseInstigator, FName Tag);

	// ---------- search / spots / catch

	/** Next search step: a hiding spot to check now and then, else a random point */
	void NextSearchStep();

	/** Unchecked hiding spot within the search area closest to the stalker, or null */
	AHidingSpot* FindSpotToCheck() const;

	void FinishSpotCheck();

	void CatchPlayer(AHidingSpot* FromSpot);

	APawn* GetPlayerPawn() const;
	UHidingComponent* GetPlayerHiding() const;

	void DrawDebug() const;

	TWeakObjectPtr<AStalkerCharacter> Stalker;

	EStalkerState State = EStalkerState::Dormant;

	// movement
	EMoveResult MoveResult = EMoveResult::None;
	TWeakObjectPtr<AActor> MoveGoalActor;
	FVector MoveGoal = FVector::ZeroVector;
	FVector StuckCheckLocation = FVector::ZeroVector;
	float StuckTimer = 0.0f;
	float DoorCheckTimer = 0.0f;
	float DoorPauseTimer = 0.0f;

	// doors
	TMap<TWeakObjectPtr<ADoorActor>, float> DoorsOpenedAt;
	TWeakObjectPtr<ADoorActor> BlockingDoor;
	float BlockingDoorTime = -100.0f;
	int32 BlockingDoorRattles = 0;

	// standing and looking around
	float WaitTimer = 0.0f;
	float LookTimer = 0.0f;
	float LookBaseYaw = 0.0f;
	bool bWaiting = false;
	bool bLookingAround = false;

	// route
	TWeakObjectPtr<AStalkerRoute> Route;
	int32 RouteIndex = INDEX_NONE;
	int32 PreviousRouteIndex = INDEX_NONE;
	int32 RouteDirection = 1;
	int32 RouteFailures = 0;

	// scripted move / leaving
	bool bScriptIgnoresPlayer = false;
	bool bHideOnArrival = false;
	EStalkerPace ScriptPace = EStalkerPace::Walk;

	/** Game time until which it has no senses (after a load) */
	float SenseGraceEndTime = -1.0f;

	// senses
	TWeakObjectPtr<APawn> CachedPlayer;
	FVector LastKnownLocation = FVector::ZeroVector;
	float LastSeenTime = -100.0f;
	float Awareness = 0.0f;
	float SenseTimer = 0.0f;
	bool bCanSeePlayer = false;
	bool bPlayerWasHidden = false;

	// light
	float PlayerLightLevel = 1.0f;
	float PlayerVisibility = 1.0f;
	bool bInPlayerBeam = false;
	bool bSeesLightSpot = false;
	bool bSeesPeekingPlayer = false;
	float LightSpotTimer = 0.0f;
	FVector LightSpotLocation = FVector::ZeroVector;

	// investigate
	FVector InvestigateLocation = FVector::ZeroVector;
	TWeakObjectPtr<AHidingSpot> SuspectSpot;
	float InvestigateLoudness = 0.0f;
	float InvestigateStartTime = 0.0f;
	bool bInvestigatingSight = false;

	// search
	FVector SearchCenter = FVector::ZeroVector;
	float SearchAreaRadius = 800.0f;
	float SearchTimeLeft = 0.0f;
	EStalkerPace SearchPace = EStalkerPace::Walk;
	TArray<TWeakObjectPtr<AHidingSpot>> CheckedSpots;
	bool bSearchAfterChase = false;

	// hiding spot check
	enum class ECheckPhase : uint8 { Approach, Face, Look, Close };
	TWeakObjectPtr<AHidingSpot> CheckSpot;
	ECheckPhase CheckPhase = ECheckPhase::Approach;
	float CheckTimer = 0.0f;
	bool bKnowsPlayerInSpot = false;
	bool bReturnToSearchAfterCheck = false;
	bool bSpotDoorsOpen = false;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "HorrorVisionLibrary.h"
#include "WatchableComponent.generated.h"

class APawn;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FWatchStateChangedSignature, APawn*, Player, EWatchState, NewState, EWatchState, OldState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWatchSignature, APawn*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWatchLookSignature, APawn*, Player, float, LookTime);

/**
 *  Makes its actor aware of the player's gaze: Not Visible / Peripheral (on screen) / Looked At,
 *  plus how long the player has been looking at it.
 *
 *  Uses: a figure that vanishes when looked at directly, a painting that changes when the player
 *  turns away, "look at it for 3 s" quest objectives, fear rising while staring at something.
 *
 *  Checked about 10 times a second by UWatchSubsystem (see UHorrorVisionLibrary for what "seen" means).
 *  Every event passes Player: the pawn that sees it (may be null when the player has no pawn).
 *  Events fire on state changes: On Seen / On Stopped Seeing (on screen or not), On Look Started /
 *  On Look Ended (centre of the screen), On Look Time Reached (LookTimeThreshold seconds of continuous look).
 *
 *  Quest events (when WatchTag is set): Event.Watch.Seen each time it comes into view,
 *  Event.Watch.LookedAt when the look time is reached (or when a look starts, if LookTimeThreshold is 0).
 *  Context: WatchTag.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UWatchableComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UWatchableComponent();

	/** Any state change */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchStateChangedSignature OnWatchStateChanged;

	/** Came into view (Peripheral or Looked At) from Not Visible */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchSignature OnSeen;

	/** Went out of view */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchSignature OnStoppedSeeing;

	/** The player started looking straight at it */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchSignature OnLookStarted;

	/** The player looked away; LookTime = how long that look lasted */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchLookSignature OnLookEnded;

	/** One look lasted LookTimeThreshold seconds. Fires once per look */
	UPROPERTY(BlueprintAssignable, Category = "Watch")
	FWatchLookSignature OnLookTimeReached;

	UFUNCTION(BlueprintPure, Category = "Watch")
	EWatchState GetWatchState() const { return State; }

	/** On screen (Peripheral or Looked At) */
	UFUNCTION(BlueprintPure, Category = "Watch")
	bool IsSeen() const { return State != EWatchState::NotVisible; }

	UFUNCTION(BlueprintPure, Category = "Watch")
	bool IsLookedAt() const { return State == EWatchState::LookedAt; }

	/** Seconds of the current look (0 when not looked at) */
	UFUNCTION(BlueprintPure, Category = "Watch")
	float GetLookTime() const { return LookTime; }

	/** The player pawn of the last check (the one that sees / saw it), may be null */
	UFUNCTION(BlueprintPure, Category = "Watch")
	APawn* GetPlayer() const { return Viewer.Get(); }

	/** Seconds of all looks together */
	UFUNCTION(BlueprintPure, Category = "Watch")
	float GetTotalLookTime() const { return TotalLookTime; }

	/** Turns checking on or off. Off counts as Not Visible (fires the "ended" events) */
	UFUNCTION(BlueprintCallable, Category = "Watch")
	void SetWatchEnabled(bool bEnabled);

	/** Called by UWatchSubsystem. PlayerController may be null (no player yet) */
	void UpdateWatch(const APlayerController* PlayerController, float DeltaTime);

protected:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Watch")
	bool bWatchEnabled = true;

	/** Degrees from the screen centre that count as looking at it. Small = must look straight at it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch", meta = (ClampMin = 1, ClampMax = 60, Units = "Degrees"))
	float LookAngle = 10.0f;

	/** Farther than this counts as Not Visible. 0 = no limit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch", meta = (ClampMin = 0, Units = "cm"))
	float MaxDistance = 3000.0f;

	/** Also require one of the actor's meshes to have been rendered recently. Turn off for actors hidden in game */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch")
	bool bRequireRendered = true;

	/** Seconds of one continuous look that fire On Look Time Reached. 0 = off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch", meta = (ClampMin = 0, Units = "s"))
	float LookTimeThreshold = 0.0f;

	/** Context tag of the quest events Event.Watch.Seen / .LookedAt, e.g. Watch.Kitchen.Painting. Empty = no quest events */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch|Story")
	FGameplayTag WatchTag;

	/** Fear spike when it comes into view (UFearComponent). 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch|Fear", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnSeen = 0.0f;

	/** Fear spike when the player starts looking straight at it. 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch|Fear", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnLookStarted = 0.0f;

	/** Fear spike when one look lasts LookTimeThreshold seconds. 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch|Fear", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnLookTimeReached = 0.0f;

	/** Fear added per second while looked at. 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Watch|Fear", meta = (ClampMin = 0))
	float FearPerSecondLooked = 0.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** Moves to NewState and fires the matching events */
	void SetState(EWatchState NewState);

	/** Reports a quest event with WatchTag as context (when set) */
	void ReportWatchEvent(const FGameplayTag& EventTag) const;

	/** Adds a fear spike to the player (no-op for 0) */
	void AddFear(float Amount) const;

	/** Pawn of the player who sees it, from the last check */
	TWeakObjectPtr<APawn> Viewer;

	EWatchState State = EWatchState::NotVisible;
	float LookTime = 0.0f;
	float TotalLookTime = 0.0f;
	bool bLookTimeReached = false;
};

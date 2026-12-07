// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ForcedLookComponent.generated.h"

class APlayerController;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FForcedLookFinishedSignature);

/**
 *  Turns the player's view towards a point or a (possibly moving) component, holds it there,
 *  then gives control back. Look input is ignored while it runs, movement optionally too
 *  (the engine's stacked SetIgnoreLookInput / SetIgnoreMoveInput, so other systems can lock input as well).
 *
 *  Lives on AHorrorMainPlayerController ("Forced Look"). Usually started through
 *  UHorrorCameraLibrary (Force Look At Location / Component) or by AJumpscareActor.
 *  Ticks only while a look is running.
 *
 *  Phases: Turn (eased rotation over TurnTime) -> Hold (keeps tracking the target for HoldTime,
 *  or until Stop Forced Look when HoldTime < 0) -> finished: input released, On Forced Look Finished.
 *  Starting a new look while one runs replaces it (input stays locked, no double lock).
 *  An item being inspected is put back first.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UForcedLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UForcedLookComponent();

	/** Looks at a fixed world location */
	UFUNCTION(BlueprintCallable, Category = "Camera|Forced Look")
	void LookAtLocation(FVector Location, float TurnTime = 0.4f, float HoldTime = 1.0f, bool bLockMovement = true);

	/** Looks at a component (optionally one of its sockets) and follows it while it moves */
	UFUNCTION(BlueprintCallable, Category = "Camera|Forced Look")
	void LookAtComponent(USceneComponent* Target, FName SocketName = NAME_None, float TurnTime = 0.4f, float HoldTime = 1.0f, bool bLockMovement = true);

	/** Ends the current look and gives control back. Does nothing when no look runs */
	UFUNCTION(BlueprintCallable, Category = "Camera|Forced Look")
	void StopForcedLook();

	/** True while a look is turning or holding */
	UFUNCTION(BlueprintPure, Category = "Camera|Forced Look")
	bool IsForcedLookActive() const { return bActive; }

	/** Fires when a look ends (hold time over or stopped). Not fired when a look is replaced by a new one */
	UPROPERTY(BlueprintAssignable, Category = "Camera|Forced Look")
	FForcedLookFinishedSignature OnForcedLookFinished;

protected:

	/** While holding, how fast the view follows a moving target (RInterpTo speed). 0 = snaps every frame */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Forced Look", meta = (ClampMin = 0))
	float TrackingSpeed = 12.0f;

	/** Easing exponent of the turn. 1 = linear, 2-3 = smooth start and stop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Forced Look", meta = (ClampMin = 1))
	float TurnEaseExponent = 2.0f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Releases the input locks if the owner goes away mid-look */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** Shared start for both targets */
	void BeginLook(float TurnTime, float HoldTime, bool bLockMovement);

	/** Releases input, stops ticking. Broadcasts when bBroadcast */
	void FinishLook(bool bBroadcast);

	/** Current world point to look at (component socket or fixed location) */
	FVector GetTargetLocation() const;

	/** View rotation that points the camera at the target, pitch clamped to the camera manager's limits */
	FRotator GetDesiredRotation(const APlayerController* PlayerController) const;

	/** Owner as a player controller */
	APlayerController* GetPlayerController() const;

	/** Puts an inspected item back, so look input isn't spinning it during the look */
	void CancelInspection(const APlayerController* PlayerController) const;

	TWeakObjectPtr<USceneComponent> TargetComponent;
	FName TargetSocket = NAME_None;
	FVector TargetLocation = FVector::ZeroVector;

	FQuat StartRotation = FQuat::Identity;
	float TurnDuration = 0.0f;
	float HoldDuration = 0.0f;
	float Elapsed = 0.0f;

	bool bActive = false;
	bool bLookLocked = false;
	bool bMoveLocked = false;
};

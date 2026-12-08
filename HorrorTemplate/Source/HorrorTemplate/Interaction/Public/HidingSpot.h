// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InteractiveObject.h"
#include "HidingSpot.generated.h"

class UArrowComponent;
class UCameraComponent;
class UHidingComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  A place to hide: wardrobe, under a bed, a locker... E enters, E (or Esc) leaves.
 *
 *  Entering blends the view from the player's camera to HideCamera (at HideCamera's editor transform) over
 *  EnterTime; the doors (DoorA / DoorB, optional) swing open and shut behind the player. Inside the player
 *  looks around within YawLimit / PitchLimit, holds LMB to move the camera to PeekPoint (the gap between the
 *  wardrobe doors, the edge of the bed), holds Space to hold their breath, Q zooms. Leaving puts the player
 *  at ExitPoint, facing its arrow.
 *
 *  The player's own state (hidden, breath) lives in UHidingComponent on the pawn; this actor is the place:
 *  camera, doors, limits, sounds. One occupant at a time. Locks work like any interactive object
 *  (RequiredItemTag). Not saved while occupied - the player is standing at ExitPoint the whole time, so a
 *  save made in hiding loads with the player in front of the hiding spot.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AHidingSpot : public AInteractiveObject
{
	GENERATED_BODY()

public:

	AHidingSpot();

	// IInteractableInterface
	virtual FText GetInteractionText_Implementation() const override;

	// AInteractiveObject: not while someone else is inside
	virtual bool IsInteractionAvailable_Implementation() const override;

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Called by UHidingComponent when the player gets in / out. Starts doors, camera and sounds */
	void NotifyEntered(UHidingComponent* Hider);
	void NotifyExited();

	/** Look offset from the rest view (degrees), clamped to the limits */
	void SetLook(float Yaw, float Pitch);

	/** World rotation of the camera's rest view (look offsets are relative to it) */
	FRotator GetRestViewRotation() const;

	float GetYawLimit() const { return YawLimit; }
	float GetPitchLimit() const { return PitchLimit; }

	/** Moves the camera to PeekPoint (true) or back */
	void SetPeeking(bool bPeek);

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsOccupied() const { return Occupant.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsPeeking() const { return bPeeking; }

	UFUNCTION(BlueprintPure, Category = "Hiding")
	UCameraComponent* GetHideCamera() const { return HideCamera; }

	/** Where the player stands when leaving (location + facing) */
	FTransform GetExitTransform() const;

	float GetEnterTime() const { return EnterTime; }
	float GetExitTime() const { return ExitTime; }

	/** Noise (AI hearing) of getting in / out, 0..1 */
	float GetEnterNoise() const { return EnterNoiseLoudness; }

	USoundBase* GetGaspSound() const { return GaspSound; }

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** The furniture (wardrobe body, bed) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SpotMesh;

	/** Optional doors, pivot on their hinge; their editor rotation = closed. They swing around their own Z */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DoorA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DoorB;

	/** The view inside. Place and aim it in the Blueprint viewport */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> HideCamera;

	/** Where the camera goes while peeking (LMB). Only its location is used */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PeekPoint;

	/** Where the player stands after leaving; the arrow is the facing. Put it on the floor in front */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UArrowComponent> ExitPoint;

	/** Look freedom inside, around HideCamera's editor rotation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float YawLimit = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0, ClampMax = 89, Units = "deg"))
	float PitchLimit = 30.0f;

	/** Seconds of the camera blend in / out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0.05, Units = "s"))
	float EnterTime = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0.05, Units = "s"))
	float ExitTime = 0.6f;

	/** How fast the camera moves to / from PeekPoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0.1))
	float PeekSpeed = 6.0f;

	/** Doors' open angle (around their own Z; negative = the other way) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Doors", meta = (Units = "deg"))
	float DoorAOpenAngle = -70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Doors", meta = (Units = "deg"))
	float DoorBOpenAngle = 70.0f;

	/** Noise of getting in / out (AI hearing), tag "Hiding" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Sound", meta = (ClampMin = 0, ClampMax = 1))
	float EnterNoiseLoudness = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Sound")
	TObjectPtr<USoundBase> EnterSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Sound")
	TObjectPtr<USoundBase> ExitSound;

	/** Played when held breath runs out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Sound")
	TObjectPtr<USoundBase> GaspSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Text")
	FText HideText;

	/** The player got in (true) or out (false) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hiding", meta = (DisplayName = "Occupied Changed"))
	void BP_OnOccupiedChanged(bool bOccupied);

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	void ApplyDoors(float Alpha);

	/** Doors swing to Target (0 closed, 1 open); bThenClose: shut them again once open */
	void SwingDoors(bool bOpen);

	TWeakObjectPtr<UHidingComponent> Occupant;

	FQuat DoorAClosed = FQuat::Identity;
	FQuat DoorBClosed = FQuat::Identity;
	FVector CameraRestLocation = FVector::ZeroVector;
	FRotator CameraRestRotation = FRotator::ZeroRotator;

	float LookYaw = 0.0f;
	float LookPitch = 0.0f;
	float PeekAlpha = 0.0f;
	float DoorAlpha = 0.0f;
	float DoorTarget = 0.0f;

	/** Seconds until the doors shut again after an enter / exit swing (< 0 = no pending close) */
	float DoorCloseDelay = -1.0f;

	bool bPeeking = false;
};

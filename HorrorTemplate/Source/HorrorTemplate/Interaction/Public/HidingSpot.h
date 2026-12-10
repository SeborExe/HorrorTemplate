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
 *  Entering flies HideCamera from the player's view to its rest pose (its editor transform) over EnterTime,
 *  through EntryPoint if it is placed (a point outside the furniture from which the way in is clear, e.g. low
 *  in front of a bed, so the camera doesn't cut through the frame); the doors (DoorA / DoorB, optional) swing
 *  open and shut behind the player. Leaving flies it back the same way into the player's head. Inside the player
 *  looks around within YawLimit / PitchLimit, holds LMB to move the camera to PeekPoint (the gap between the
 *  wardrobe doors, the edge of the bed), holds Space to hold their breath, Q zooms. Leaving puts the player
 *  at ExitPoint, facing its arrow.
 *  Peeking widens the look limits (PeekYawLimit / PeekPitchLimit); looking to a side while peeking leans out:
 *  the camera shifts that way (PeekSideShift) and the door on that side opens further (PeekLookDoorAngle).
 *  The more the player leans, the more AI can see them (GetPeekExposure: PeekExposure .. LeanExposure).
 *
 *  AI (AStalkerCharacter) looks in from ExitPoint: Begin Inspect opens the doors a bit, End Inspect shuts them;
 *  Open Wide throws them open when it pulls the player out.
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

	/**
	 *  Called by UHidingComponent. Entering: the camera starts at FromView (the player's view) and flies in;
	 *  the hider gets OnSpotEntered when it arrives. Leaving: the camera flies to ToView (the player's head at
	 *  ExitPoint); the hider gets OnSpotExited when it arrives
	 */
	void NotifyEntered(UHidingComponent* Hider, const FTransform& FromView);
	void NotifyExited(const FTransform& ToView);

	/** Drops the occupant at once (no camera flight), e.g. when the player is destroyed */
	void ForceEmpty();

	/** AI looks in: the doors open to DoorAlpha (0..1) and stay so until End Inspect */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void BeginInspect(float DoorAlpha = 0.35f);

	/** AI is done looking: the doors shut */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void EndInspect();

	/** The doors fly fully open and stay (the player is being pulled out) */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void OpenWide();

	/** The player is inside (or getting in), not leaving */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsPlayerInside() const { return Occupant.IsValid() && (Phase == EPhase::Inside || Phase == EPhase::Entering); }

	UHidingComponent* GetOccupant() const { return Occupant.Get(); }

	/** Where someone stands to look in (ExitPoint, on the floor) */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	FVector GetInspectLocation() const;

	/** Look offset from the rest view (degrees), clamped to the limits */
	void SetLook(float Yaw, float Pitch);

	/** World rotation of the camera's rest view (look offsets are relative to it) */
	FRotator GetRestViewRotation() const;

	/** Look limits now: widen towards PeekYawLimit / PeekPitchLimit while peeking */
	float GetYawLimit() const { return FMath::Lerp(YawLimit, FMath::Max(YawLimit, PeekYawLimit), PeekAlpha); }
	float GetPitchLimit() const { return FMath::Lerp(PitchLimit, FMath::Max(PitchLimit, PeekPitchLimit), PeekAlpha); }

	/**
	 *  How much of the player shows (0..1): nothing when not peeking, PeekExposure peeking straight ahead,
	 *  up to LeanExposure leaning out to look to the side. AI can see the peeking face this much
	 */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	float GetPeekExposure() const;

	/** Moves the camera to PeekPoint (true) or back */
	void SetPeeking(bool bPeek);

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsOccupied() const { return Phase != EPhase::Empty; }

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

	/**
	 *  Waypoint of the camera flight in / out (only its location is used): a point outside the furniture from
	 *  which the way to HideCamera is clear - low in front of a bed's side, in front of the wardrobe doors at
	 *  eye height. Left at the actor's origin = picked automatically: AutoEntryFraction of the way from the
	 *  hiding camera to ExitPoint, at the camera's height
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> EntryPoint;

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

	/** Fly the camera along a curve through the entry point (false = straight line, like a plain blend) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	bool bCurvedFlight = true;

	/** With EntryPoint not placed: how far from the hiding camera towards ExitPoint the automatic entry point is (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0, ClampMax = 1))
	float AutoEntryFraction = 0.55f;

	/** How fast the camera moves to / from PeekPoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 0.1))
	float PeekSpeed = 6.0f;

	/**
	 *  While peeking the camera stops this far from anything in its way (the doors), so it never pokes into
	 *  them. Keep it above the near clip plane (10 cm by default)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding", meta = (ClampMin = 1, Units = "cm"))
	float PeekClearance = 12.0f;

	/** Peeking pushes the doors ajar by this much, so the gap actually shows something. 0 = doors stay shut */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Doors", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float PeekDoorAngle = 15.0f;

	/**
	 *  Leaning out: looking to a side while peeking pushes the door on that side further open, up to this much
	 *  more at the full PeekYawLimit (the other door stays). 0 = no leaning
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Doors", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float PeekLookDoorAngle = 35.0f;

	/** Look freedom while peeking (instead of YawLimit / PitchLimit), so you can look along the room */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Peek", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float PeekYawLimit = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Peek", meta = (ClampMin = 0, ClampMax = 89, Units = "deg"))
	float PeekPitchLimit = 40.0f;

	/** Leaning out: the camera also moves this far sideways towards where you look (at the full PeekYawLimit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Peek", meta = (ClampMin = 0, Units = "cm"))
	float PeekSideShift = 12.0f;

	/** How visible the player is to AI while peeking straight ahead (0..1, scales its sight) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Peek", meta = (ClampMin = 0, ClampMax = 1))
	float PeekExposure = 0.35f;

	/** ... and while leaning out to look fully to a side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Peek", meta = (ClampMin = 0, ClampMax = 1))
	float LeanExposure = 0.8f;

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

	/** AI started (true) / stopped looking in - creak sounds */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hiding", meta = (DisplayName = "Inspected"))
	void BP_OnInspected(bool bStarted);

	/** The doors were thrown open: the player is being pulled out (bang sound) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hiding", meta = (DisplayName = "Opened Wide"))
	void BP_OnOpenedWide();

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	void ApplyDoors(float Alpha);

	/** Doors swing to Target (0 closed, 1 open); bThenClose: shut them again once open */
	void SwingDoors(bool bOpen);

	enum class EPhase : uint8 { Empty, Entering, Inside, Exiting };

	/**
	 *  Starts a camera flight from From to To (world). With EntryPoint placed the path is: the outside view
	 *  (the player's head) arcs down / up to EntryPoint's height first and then sweeps to it (like crouching
	 *  down before crawling in, or crawling out before standing up), then a straight leg between EntryPoint
	 *  and the hiding camera. bOutsideIsStart: entering (From is outside) vs leaving (To is outside)
	 */
	void BeginFlight(const FTransform& From, const FTransform& To, float Duration, bool bOutsideIsStart);

	/** Moves the camera along the flight; true when it arrived */
	bool UpdateFlight(float DeltaSeconds);

	/** Rest pose of the camera in world space */
	FTransform GetRestViewTransform() const;

	/** World transform of whatever HideCamera hangs under */
	FTransform GetCameraParentTransform() const;

	/** PeekPoint in the space of HideCamera's parent */
	FVector GetPeekLocationInCameraSpace() const;

	/** EntryPoint, or the automatic one when it isn't placed */
	FVector GetEntryLocation() const;

	TWeakObjectPtr<UHidingComponent> Occupant;
	EPhase Phase = EPhase::Empty;

	/** The flight path sampled into points, with the distance along it at each point (even speed) */
	TArray<FVector> FlightPoints;
	TArray<float> FlightDistances;
	FQuat FlightStartRotation = FQuat::Identity;
	FQuat FlightEndRotation = FQuat::Identity;
	float FlightElapsed = 0.0f;
	float FlightDuration = 1.0f;

	FQuat DoorAClosed = FQuat::Identity;
	FQuat DoorBClosed = FQuat::Identity;
	FVector CameraRestLocation = FVector::ZeroVector;
	FRotator CameraRestRotation = FRotator::ZeroRotator;

	float LookYaw = 0.0f;
	float LookPitch = 0.0f;
	float PeekAlpha = 0.0f;

	/** How far the camera may go towards PeekPoint before something is in the way (0..1) */
	float PeekReach = 1.0f;

	/** Camera reach from the rest pose towards Target (world), limited by PeekClearance */
	float ComputePeekReach(const FVector& Target) const;

	/** -1 (looking fully left while peeking) .. 1 (fully right) */
	float GetLeanSide() const;

	/** Which side of the camera each door is on (-1 left, 1 right, 0 no door), from the editor poses */
	float DoorASide = 0.0f;
	float DoorBSide = 0.0f;
	float DoorAlpha = 0.0f;
	float DoorTarget = 0.0f;

	/** Seconds until the doors shut again after an enter / exit swing (< 0 = no pending close) */
	float DoorCloseDelay = -1.0f;

	/** Door swing speed, alphas per second (normal swing ~0.33 s) */
	float DoorSwingSpeed = 3.0f;

	bool bPeeking = false;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "SaveKitSaveable.h"
#include "Engine/TimerHandle.h"
#include "JumpscareActor.generated.h"

class UBoxComponent;
class UCameraShakeBase;
class USceneComponent;
class USoundBase;

/** When the jumpscare may fire relative to the player's gaze (see UHorrorVisionLibrary) */
UENUM(BlueprintType)
enum class EJumpscareWatchRule : uint8
{
	/** Fires at once */
	Always,
	/** Waits until the spot is off screen or hidden - something appears behind the player's back */
	WhenNotSeen UMETA(DisplayName = "Only When Not Seen"),
	/** Waits until the player looks straight at the spot - the figure in the window */
	WhenLookedAt UMETA(DisplayName = "Only When Looked At")
};

/**
 *  A one-shot scare: something appears, a sting plays, the camera jolts and the player's view
 *  is pulled towards it, then it's gone.
 *
 *  Set up: make a Blueprint subclass, add the scary meshes under the root (set their collision
 *  to NoCollision - hidden actors still collide), move LookTarget to where the eyes should go
 *  (e.g. the face), size the Trigger box. Or call Trigger Jumpscare from any Blueprint and turn
 *  bTriggerOnOverlap off.
 *
 *  Sequence on Trigger Jumpscare: (wait for WatchRule) -> (TriggerDelay) -> show the actor, sound, camera shake, forced
 *  look at LookTarget, fear spike (FearAmount), "Jumpscare Started", quest event Event.Scare.Triggered (context: ScareTag)
 *  -> after VisibleTime: hide again, "Jumpscare Ended".
 *  Animations, lights flickering, a door slamming etc. go into "Jumpscare Started".
 *
 *  Saving (SaveKit, level scope): bHasTriggered is saved, so a once-only scare doesn't replay
 *  after loading.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AJumpscareActor : public AActor, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	AJumpscareActor();

	/** Starts the scare (after TriggerDelay) if CanTrigger allows it. InstigatorActor is the player pawn, may be null */
	UFUNCTION(BlueprintCallable, Category = "Jumpscare")
	void TriggerJumpscare(AActor* InstigatorActor = nullptr);

	/** True when the scare may start now: not running, not already used up, story tags satisfied */
	UFUNCTION(BlueprintPure, Category = "Jumpscare")
	bool CanTrigger() const;

	/** Lets a bTriggerOnce scare fire again */
	UFUNCTION(BlueprintCallable, Category = "Jumpscare")
	void ResetJumpscare();

	/** Stops waiting for the gaze condition (Watch Rule) */
	UFUNCTION(BlueprintCallable, Category = "Jumpscare")
	void CancelPendingJumpscare();

	/** True while triggered but waiting for the gaze condition */
	UFUNCTION(BlueprintPure, Category = "Jumpscare")
	bool IsJumpscarePending() const { return bPending; }

	/** True while the scare is running (from the trigger until it ends) */
	UFUNCTION(BlueprintPure, Category = "Jumpscare")
	bool IsJumpscareRunning() const { return bRunning; }

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** Player pawns entering this box trigger the scare (when bTriggerOnOverlap) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Trigger;

	/** Where the player's view is pulled to. Move it to the scary part, e.g. the face */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> LookTarget;

	// --- trigger

	/** Fire when the player walks into the Trigger box. Off = only Trigger Jumpscare starts it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	bool bTriggerOnOverlap = true;

	/** Fire only once (saved). Off = can fire again after it ended */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	bool bTriggerOnce = true;

	/** Story flags (quest granted tags) that must all be set. Empty = no requirement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	FGameplayTagContainer RequiredStoryTags;

	/** Story flags that block the scare when any is set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	FGameplayTagContainer BlockedByStoryTags;

	/**
	 *  Gaze condition. When not met at the trigger, the scare waits and checks 10x a second:
	 *  while the player stays in the Trigger box (overlap), or until Cancel Pending Jumpscare (Blueprint call).
	 *  Tested points: LookTarget and the actor's meshes (hidden or not)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	EJumpscareWatchRule WatchRule = EJumpscareWatchRule::Always;

	/** Degrees from the screen centre that count as looking at the spot (Only When Looked At) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger", meta = (ClampMin = 1, ClampMax = 60, Units = "Degrees", EditCondition = "WatchRule != EJumpscareWatchRule::Always"))
	float WatchLookAngle = 15.0f;

	/** Seconds between the trigger and the scare. 0 = at once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger", meta = (ClampMin = 0))
	float TriggerDelay = 0.0f;

	/** Context tag of Event.Scare.Triggered, e.g. Scare.Kitchen.Window, so a quest can react to this scare */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Trigger")
	FGameplayTag ScareTag;

	// --- visuals

	/** Keep the actor hidden until the scare and hide it again afterwards */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Visuals")
	bool bHiddenOutsideScare = true;

	/** How long it stays visible. 0 or less = stays until the level ends (or you hide it in Blueprint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Visuals")
	float VisibleTime = 1.2f;

	// --- sound

	/** The sting. Empty = no sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Sound", meta = (ClampMin = 0))
	float SoundVolume = 1.0f;

	/** Play the sound at LookTarget (3D, uses the sound's attenuation) instead of straight into the ears (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Sound")
	bool bSoundIn3D = false;

	// --- camera

	/** Camera shake. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera")
	TSubclassOf<UCameraShakeBase> CameraShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera", meta = (ClampMin = 0))
	float ShakeScale = 1.0f;

	/** Pull the player's view to LookTarget */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera")
	bool bForceLook = true;

	/** Seconds to turn to LookTarget. Short = a snap, 0 = instant */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera", meta = (ClampMin = 0, EditCondition = "bForceLook"))
	float LookTurnTime = 0.15f;

	/** Seconds the view is held on LookTarget after the turn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera", meta = (ClampMin = 0, EditCondition = "bForceLook"))
	float LookHoldTime = 0.8f;

	/** Also stop the player from walking during the look */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Camera", meta = (EditCondition = "bForceLook"))
	bool bLockMovement = true;

	// --- fear

	/** Fear spike added to the player (UFearComponent), decays afterwards. 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jumpscare|Fear", meta = (ClampMin = 0, ClampMax = 1))
	float FearAmount = 0.6f;

	// --- state

	/** Set when the scare has fired. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Jumpscare")
	bool bHasTriggered = false;

	/** The scare started: play animations, flicker lights, slam a door... InstigatorActor may be null */
	UFUNCTION(BlueprintImplementableEvent, Category = "Jumpscare", meta = (DisplayName = "Jumpscare Started"))
	void BP_OnJumpscareStarted(AActor* InstigatorActor);

	/** VisibleTime is over and the actor was hidden again (if bHiddenOutsideScare) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Jumpscare", meta = (DisplayName = "Jumpscare Ended"))
	void BP_OnJumpscareEnded();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Runs the scare itself, after TriggerDelay */
	virtual void StartJumpscare();

	/** Hides the actor again after VisibleTime */
	virtual void EndJumpscare();

private:

	UFUNCTION()
	void HandleTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Trigger from overlap or Blueprint: fires now when the watch rule allows, otherwise waits */
	void TryTrigger(AActor* InstigatorActor, bool bFromOverlap);

	/** Starts the scare (delay, then StartJumpscare) */
	void FireJumpscare(AActor* InstigatorActor);

	/** Gaze condition of WatchRule, checked now */
	bool IsWatchRuleMet() const;

	/** Timer while pending: fires when the rule is met, gives up when the player left the box */
	void CheckPending();

	/** Turns the trigger box's overlaps on or off */
	void SetTriggerEnabled(bool bEnabled);

	/** Visibility and trigger state outside a running scare, from bHasTriggered (BeginPlay, load, reset) */
	void ApplyRestingState();

	TWeakObjectPtr<AActor> PendingInstigator;
	FTimerHandle DelayTimer;
	FTimerHandle VisibleTimer;
	FTimerHandle PendingTimer;
	bool bRunning = false;
	bool bPending = false;
	bool bPendingFromOverlap = false;
};

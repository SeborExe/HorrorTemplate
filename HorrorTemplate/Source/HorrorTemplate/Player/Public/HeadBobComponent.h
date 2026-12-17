// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Chaos/ChaosEngineInterface.h"
#include "HeadBobComponent.generated.h"

class ACharacter;
class UCameraComponent;
class UFearComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFootstepSignature, TEnumAsByte<EPhysicalSurface>, Surface, FVector, Location, float, Loudness);

/**
 *  Head bob and footsteps for a first person character, driven by its ground speed.
 *
 *  Bob: an additive offset on the character's camera (UCameraComponent::AddAdditiveOffset, so it
 *  stacks with control rotation and camera shakes): up/down twice per stride, a side sway and a
 *  little roll once per stride, a small nod. Walk and sprint values are blended by speed between
 *  ReferenceWalkSpeed and ReferenceSprintSpeed. Landing dips the view.
 *
 *  Footsteps: one per step, on the low point of the bob, so sound and camera match. The surface
 *  comes from the Physical Material under the feet (Project Settings -> Physics -> Physical Surface
 *  names; assign Physical Materials to the floor materials). OnFootstep fires for every step and
 *  landing - a hook for noise for AI later.
 *
 *  Breathing: a slow rise and fall of the view (plus a small nod) that never stops, so standing still isn't
 *  perfectly static. It gets faster and deeper with the player's fear (UFearComponent on the owner) and with
 *  exertion, which builds up while sprinting and wears off when the sprint ends. Weaker while walking (the
 *  bob takes over). Follows the bob setting (SetBobEnabled / SetBobScale).
 *
 *  Crouch: while the character is crouched (ACharacter::bIsCrouched) the camera's parent (the first
 *  person arms mesh) is lowered by CrouchViewDrop, smoothly, so view and arms go down together. The
 *  engine keeps the meshes where they are when the capsule shrinks, so without this the view wouldn't
 *  move. Crouched steps bob less and are quieter.
 *
 *  Ticks only for the locally controlled pawn.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHeadBobComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UHeadBobComponent();

	/** Every step and landing: surface under the feet, where, and the noise loudness 0..1 (walk = WalkNoiseLoudness .. sprint = 1, × CrouchFootstepScale crouched; landing by fall speed) */
	UPROPERTY(BlueprintAssignable, Category = "Head Bob|Footsteps")
	FFootstepSignature OnFootstep;

	/** Turns the bob on or off (footsteps keep playing). Off blends the camera back to rest */
	UFUNCTION(BlueprintCallable, Category = "Head Bob")
	void SetBobEnabled(bool bEnabled) { bBobEnabled = bEnabled; }

	/** Global multiplier for the bob, e.g. a "camera bob" accessibility slider. 0 = off */
	UFUNCTION(BlueprintCallable, Category = "Head Bob")
	void SetBobScale(float NewScale) { BobScale = FMath::Max(NewScale, 0.0f); }

protected:

	// --- bob

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob")
	bool bBobEnabled = true;

	/** Multiplies every bob amplitude */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float BobScale = 1.0f;

	/** Speed (cm/s) that counts as walking. Match the pawn's WalkSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 1))
	float ReferenceWalkSpeed = 150.0f;

	/** Speed (cm/s) that counts as sprinting. Match the pawn's SprintSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 1))
	float ReferenceSprintSpeed = 400.0f;

	/** Below this speed the character counts as standing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float MinMoveSpeed = 20.0f;

	/** Distance (cm) of one step when walking / sprinting. Shorter = faster steps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 1))
	float WalkStepLength = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 1))
	float SprintStepLength = 85.0f;

	/** Up/down (cm) when walking / sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float WalkVerticalAmplitude = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float SprintVerticalAmplitude = 2.2f;

	/** Side sway (cm) when walking / sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float WalkSwayAmplitude = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float SprintSwayAmplitude = 1.4f;

	/** Roll (degrees) when walking / sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float WalkRollAmplitude = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float SprintRollAmplitude = 0.9f;

	/** Nod (degrees) when walking / sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float WalkPitchAmplitude = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0))
	float SprintPitchAmplitude = 0.7f;

	/** How fast the bob fades in when starting to move and out when stopping */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob", meta = (ClampMin = 0.1))
	float BlendSpeed = 6.0f;

	/** View dip (cm) on landing, scaled by fall speed up to LandingDipFallSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Landing", meta = (ClampMin = 0))
	float LandingDip = 4.0f;

	/** Fall speed (cm/s) that gives the full LandingDip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Landing", meta = (ClampMin = 1))
	float LandingDipFallSpeed = 600.0f;

	/** How fast the view recovers from the landing dip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Landing", meta = (ClampMin = 0.1))
	float LandingRecoverySpeed = 8.0f;

	// --- breathing

	/** Breathing offset at rest: up / down (cm). 0 = no calm breathing (it still comes with fear / exertion) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0, Units = "cm"))
	float CalmBreathAmplitude = 0.35f;

	/** Up / down (cm) at full fear or right after a long sprint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0, Units = "cm"))
	float HeavyBreathAmplitude = 1.1f;

	/** Nod (degrees) at rest / heavy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0))
	float CalmBreathPitch = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0))
	float HeavyBreathPitch = 0.45f;

	/** Breaths per second at rest / heavy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0.01))
	float CalmBreathRate = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0.01))
	float HeavyBreathRate = 0.6f;

	/** How much fear (0..1) drives the breathing. 0 = fear doesn't change it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0, ClampMax = 1))
	float FearBreathInfluence = 1.0f;

	/** Seconds of sprinting to get fully out of breath */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0.1, Units = "s"))
	float ExertionBuildTime = 5.0f;

	/** Seconds to get the breath back after sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0.1, Units = "s"))
	float ExertionRecoveryTime = 7.0f;

	/** Breathing multiplier while walking (the bob covers it); 1 = as strong as standing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Breathing", meta = (ClampMin = 0, ClampMax = 1))
	float MovingBreathScale = 0.35f;

	// --- crouch

	/** How far the view (and the arms) go down while crouched */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Crouch", meta = (ClampMin = 0, Units = "cm"))
	float CrouchViewDrop = 60.0f;

	/** How fast the view moves down / up when crouching / standing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Crouch", meta = (ClampMin = 0.1))
	float CrouchTransitionSpeed = 9.0f;

	/** Bob multiplier while crouched */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Crouch", meta = (ClampMin = 0))
	float CrouchBobScale = 0.6f;

	/** Footstep volume and loudness multiplier while crouched */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Crouch", meta = (ClampMin = 0))
	float CrouchFootstepScale = 0.35f;

	// --- footsteps

	/** Step sound per surface type. Surfaces missing here use DefaultFootstepSound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	TMap<TEnumAsByte<EPhysicalSurface>, TObjectPtr<USoundBase>> FootstepSounds;

	/**
	 *  Walking steps for surfaces without an entry in Footstep Sounds: one picked at random per step (never the same
	 *  twice in a row). Empty = the Footstep Walk Sounds of Project Settings -> Horror Template -> Default Sounds
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepVariants;

	/** Sprinting steps, like Footstep Variants. Empty = the project default, else the walking ones */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	TArray<TObjectPtr<USoundBase>> SprintFootstepVariants;

	/** Landing after a jump / fall (surfaces without an entry). Empty = the project default, else a step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	TObjectPtr<USoundBase> LandingFootstepSound;

	/** Last resort for surfaces without an entry when no variants are set. Empty = silent there */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	TObjectPtr<USoundBase> DefaultFootstepSound;

	/** Volume when walking / sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0))
	float WalkFootstepVolume = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0))
	float SprintFootstepVolume = 1.0f;

	/** Volume of the landing step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0))
	float LandingFootstepVolume = 1.0f;

	/** Random pitch range applied to each step, so repeats don't sound identical */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0, ClampMax = 0.5))
	float PitchVariation = 0.08f;

	/** Random volume range of each step (share of its volume, ±) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0, ClampMax = 0.5))
	float VolumeVariation = 0.12f;

	/** Noise loudness (0..1, for AI hearing) of a walking step; sprinting steps and hard landings are 1. Crouched × CrouchFootstepScale */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 0, ClampMax = 1))
	float WalkNoiseLoudness = 0.3f;

	/** Report steps and landings as noise (UHorrorNoiseLibrary, tag "Footstep") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps")
	bool bMakeFootstepNoise = true;

	/** How far below the capsule bottom the floor trace reaches (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Head Bob|Footsteps", meta = (ClampMin = 1))
	float FloorTraceDistance = 40.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	UFUNCTION()
	void HandleLanded(const FHitResult& Hit);

	/** Traces under the feet, plays the surface's sound, broadcasts OnFootstep */
	void PlayFootstep(float Volume, float Loudness, bool bSprint, bool bLanding);

	/** Landing sound or a random variant (sprint / walk); null when none is set */
	USoundBase* PickFootstepVariant(bool bSprint, bool bLanding);

	/** Owner as a character */
	ACharacter* GetCharacter() const;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	/** The camera's parent (first person arms), lowered while crouched */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ViewRoot;

	/** ViewRoot's relative location when standing */
	FVector ViewRootBaseLocation = FVector::ZeroVector;

	/** Current crouch drop (cm), moving towards CrouchViewDrop or 0 */
	float CurrentCrouchDrop = 0.0f;

	/** Stride phase in radians: one step = PI */
	float Phase = 0.0f;

	/** 0 standing .. 1 moving, blended */
	float MoveBlend = 0.0f;

	/** 0 walk .. 1 sprint, from speed */
	float SprintAlpha = 0.0f;

	/** Current landing dip (cm), recovers to 0 */
	float CurrentLandingDip = 0.0f;

	/** Fall speed of the last frame in the air, for the landing dip */
	float LastFallSpeed = 0.0f;

	/** Index of the last variant played, so the next one differs */
	int32 LastFootstepIndex = INDEX_NONE;

	/** The owner's fear, for the breathing (may be null) */
	UPROPERTY(Transient)
	TObjectPtr<UFearComponent> FearSource;

	/** Breathing cycle in radians */
	float BreathPhase = 0.0f;

	/** 0 calm .. 1 heavy, eased */
	float BreathIntensity = 0.0f;

	/** 0 rested .. 1 out of breath from sprinting */
	float Exertion = 0.0f;
};

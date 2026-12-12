// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StalkerTypes.h"
#include "StalkerSoundComponent.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** How worked up the stalker is, for its sounds */
UENUM(BlueprintType)
enum class EStalkerSoundMood : uint8
{
	/** Dormant / hidden: no sounds at all */
	Silent,
	/** Idle, patrol, scripted move, leaving */
	Calm,
	/** Checking a noise, searching, looking into a hiding spot */
	Alert,
	/** Chasing / catching */
	Chase
};

/**
 *  The stalker's own sounds (on AStalkerCharacter as "Sounds"); all 3D at the stalker, so the player can tell
 *  where it is through walls. Silent while Dormant or hidden.
 *   - Footsteps: one every FootstepStride cm walked (faster when it hurries / runs), at its feet.
 *   - Breathing: a looping sound attached to it, louder when alert and in a chase.
 *   - Voice: a random sound from the list for its mood (Calm / Alert / Chase) every few seconds.
 *  The sound assets' attenuation is used unless Attenuation is set here. Sound class: Effects.
 *  Not a noise for the AI.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UStalkerSoundComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UStalkerSoundComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The stalker's state changed (from AStalkerCharacter) */
	void HandleStateChanged(EStalkerState NewState);

	UFUNCTION(BlueprintPure, Category = "Stalker|Sound")
	EStalkerSoundMood GetMood() const { return Mood; }

	/** Plays a random sound from the current mood's list now (e.g. from an animation) */
	UFUNCTION(BlueprintCallable, Category = "Stalker|Sound")
	void PlayVoiceNow();

	/** Used for every sound below instead of the assets' own attenuation (empty = the assets') */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound")
	TObjectPtr<USoundAttenuation> Attenuation;

	// ---------- footsteps

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Footsteps")
	TObjectPtr<USoundBase> FootstepSound;

	/** Distance walked per step (≈ half a stride) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Footsteps", meta = (ClampMin = 10, Units = "cm"))
	float FootstepStride = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Footsteps", meta = (ClampMin = 0))
	float FootstepVolume = 1.0f;

	/** Steps in a chase are this much louder (heavier, faster) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Footsteps", meta = (ClampMin = 0))
	float ChaseFootstepVolumeScale = 1.4f;

	// ---------- breathing

	/** Looping asset; starts when it is present and not Dormant */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Breathing")
	TObjectPtr<USoundBase> BreathingSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Breathing", meta = (ClampMin = 0))
	float CalmBreathingVolume = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Breathing", meta = (ClampMin = 0))
	float AlertBreathingVolume = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Breathing", meta = (ClampMin = 0))
	float ChaseBreathingVolume = 1.0f;

	/** Seconds to blend the breathing volume between moods */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Breathing", meta = (ClampMin = 0, Units = "s"))
	float BreathingBlendTime = 1.0f;

	// ---------- voice

	/** Mutters, hums, a creak of the neck - while calm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	TArray<TObjectPtr<USoundBase>> CalmVoices;

	/** Sniffing, grunts, "where are you" - while checking / searching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	TArray<TObjectPtr<USoundBase>> AlertVoices;

	/** Growls, screams - while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	TArray<TObjectPtr<USoundBase>> ChaseVoices;

	/** Seconds between calm voices (random in this range) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	FVector2D CalmVoiceInterval = FVector2D(10.0, 25.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	FVector2D AlertVoiceInterval = FVector2D(4.0, 9.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice")
	FVector2D ChaseVoiceInterval = FVector2D(2.5, 5.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice", meta = (ClampMin = 0))
	float VoiceVolume = 1.0f;

	/** Height of the voice / breathing above the actor's centre (≈ the head) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound|Voice", meta = (Units = "cm"))
	float HeadHeight = 70.0f;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	static EStalkerSoundMood GetMoodForState(EStalkerState State);

	void UpdateFootsteps(float DeltaTime);
	void UpdateBreathing(float DeltaTime);
	void UpdateVoice(float DeltaTime);
	void ScheduleNextVoice();
	float GetTargetBreathingVolume() const;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> BreathingComponent;

	EStalkerSoundMood Mood = EStalkerSoundMood::Silent;
	EStalkerState LastState = EStalkerState::Dormant;
	float StepDistance = 0.0f;
	float BreathingVolume = 0.0f;
	float VoiceTimer = 0.0f;
	int32 LastVoiceIndex = INDEX_NONE;
};

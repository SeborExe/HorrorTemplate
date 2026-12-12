// Copyright Epic Games, Inc. All Rights Reserved.

#include "StalkerSoundComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace StalkerSoundPrivate
{
	/** Slower than this (cm/s) counts as standing: no steps */
	constexpr float MinStepSpeed = 20.0f;
}

UStalkerSoundComponent::UStalkerSoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UStalkerSoundComponent::BeginPlay()
{
	Super::BeginPlay();
	ScheduleNextVoice();
}

void UStalkerSoundComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BreathingComponent)
	{
		BreathingComponent->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

EStalkerSoundMood UStalkerSoundComponent::GetMoodForState(EStalkerState State)
{
	switch (State)
	{
	case EStalkerState::Dormant:
		return EStalkerSoundMood::Silent;

	case EStalkerState::Investigate:
	case EStalkerState::Search:
	case EStalkerState::CheckHidingSpot:
		return EStalkerSoundMood::Alert;

	case EStalkerState::Chase:
	case EStalkerState::Catching:
		return EStalkerSoundMood::Chase;

	default:
		return EStalkerSoundMood::Calm;
	}
}

void UStalkerSoundComponent::HandleStateChanged(EStalkerState NewState)
{
	LastState = NewState;
	const EStalkerSoundMood NewMood = GetMoodForState(NewState);
	if (NewMood == Mood)
	{
		return;
	}

	const bool bWorkedUp = static_cast<uint8>(NewMood) > static_cast<uint8>(Mood);
	Mood = NewMood;

	// getting worked up: the next voice comes soon; calming down: a full pause first
	ScheduleNextVoice();
	if (bWorkedUp)
	{
		VoiceTimer = FMath::Min(VoiceTimer, 1.0f);
	}
}

void UStalkerSoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// hidden (Deactivate(true), not yet appeared) = silent whatever the state
	const AActor* OwnerActor = GetOwner();
	if (OwnerActor && OwnerActor->IsHidden())
	{
		Mood = EStalkerSoundMood::Silent;
	}
	else if (Mood == EStalkerSoundMood::Silent)
	{
		Mood = GetMoodForState(LastState);
	}

	UpdateFootsteps(DeltaTime);
	UpdateBreathing(DeltaTime);
	UpdateVoice(DeltaTime);
}

void UStalkerSoundComponent::UpdateFootsteps(float DeltaTime)
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter || !FootstepSound || Mood == EStalkerSoundMood::Silent)
	{
		StepDistance = 0.0f;
		return;
	}

	const float Speed = OwnerCharacter->GetVelocity().Size2D();
	if (Speed < StalkerSoundPrivate::MinStepSpeed)
	{
		// the first step after standing comes quickly
		StepDistance = FootstepStride * 0.6f;
		return;
	}

	StepDistance += Speed * DeltaTime;
	if (StepDistance < FootstepStride)
	{
		return;
	}
	StepDistance -= FootstepStride;

	const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.0f;
	const FVector Feet = OwnerCharacter->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);
	const float Volume = FootstepVolume * (Mood == EStalkerSoundMood::Chase ? ChaseFootstepVolumeScale : 1.0f);

	UGameplayStatics::PlaySoundAtLocation(this, FootstepSound, Feet, Volume, FMath::FRandRange(0.95f, 1.05f), 0.0f, Attenuation);
}

float UStalkerSoundComponent::GetTargetBreathingVolume() const
{
	switch (Mood)
	{
	case EStalkerSoundMood::Calm:
		return CalmBreathingVolume;
	case EStalkerSoundMood::Alert:
		return AlertBreathingVolume;
	case EStalkerSoundMood::Chase:
		return ChaseBreathingVolume;
	default:
		return 0.0f;
	}
}

void UStalkerSoundComponent::UpdateBreathing(float DeltaTime)
{
	if (!BreathingSound)
	{
		return;
	}

	const float Target = GetTargetBreathingVolume();
	const float Rate = BreathingBlendTime > KINDA_SMALL_NUMBER ? DeltaTime / BreathingBlendTime : 1.0f;
	BreathingVolume = FMath::Abs(Target - BreathingVolume) <= Rate ? Target : BreathingVolume + FMath::Sign(Target - BreathingVolume) * Rate;

	if (BreathingVolume <= KINDA_SMALL_NUMBER)
	{
		if (BreathingComponent && BreathingComponent->IsPlaying())
		{
			BreathingComponent->Stop();
		}
		return;
	}

	if (!BreathingComponent)
	{
		USceneComponent* Root = GetOwner() ? GetOwner()->GetRootComponent() : nullptr;
		if (!Root)
		{
			return;
		}

		// kept (no auto destroy) and restarted when it comes back
		BreathingComponent = UGameplayStatics::SpawnSoundAttached(BreathingSound, Root, NAME_None, FVector(0.0f, 0.0f, HeadHeight),
			EAttachLocation::KeepRelativeOffset, true, BreathingVolume, 1.0f, 0.0f, Attenuation, nullptr, false);
		return;
	}

	if (!BreathingComponent->IsPlaying())
	{
		BreathingComponent->Play();
	}
	BreathingComponent->SetVolumeMultiplier(BreathingVolume);
}

void UStalkerSoundComponent::ScheduleNextVoice()
{
	FVector2D Interval = CalmVoiceInterval;
	if (Mood == EStalkerSoundMood::Alert)
	{
		Interval = AlertVoiceInterval;
	}
	else if (Mood == EStalkerSoundMood::Chase)
	{
		Interval = ChaseVoiceInterval;
	}

	const float Min = FMath::Max(static_cast<float>(Interval.X), 0.5f);
	const float Max = FMath::Max(static_cast<float>(Interval.Y), Min);
	VoiceTimer = FMath::FRandRange(Min, Max);
}

void UStalkerSoundComponent::UpdateVoice(float DeltaTime)
{
	if (Mood == EStalkerSoundMood::Silent)
	{
		return;
	}

	VoiceTimer -= DeltaTime;
	if (VoiceTimer > 0.0f)
	{
		return;
	}

	PlayVoiceNow();
	ScheduleNextVoice();
}

void UStalkerSoundComponent::PlayVoiceNow()
{
	const TArray<TObjectPtr<USoundBase>>* Voices = nullptr;
	switch (Mood)
	{
	case EStalkerSoundMood::Calm:
		Voices = &CalmVoices;
		break;
	case EStalkerSoundMood::Alert:
		Voices = &AlertVoices;
		break;
	case EStalkerSoundMood::Chase:
		Voices = &ChaseVoices;
		break;
	default:
		return;
	}

	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor || Voices->Num() == 0)
	{
		return;
	}

	// not the same one twice in a row
	int32 Index = FMath::RandRange(0, Voices->Num() - 1);
	if (Voices->Num() > 1 && Index == LastVoiceIndex)
	{
		Index = (Index + 1) % Voices->Num();
	}
	LastVoiceIndex = Index;

	if (USoundBase* Voice = (*Voices)[Index])
	{
		const FVector Head = OwnerActor->GetActorLocation() + FVector(0.0f, 0.0f, HeadHeight);
		UGameplayStatics::PlaySoundAtLocation(this, Voice, Head, VoiceVolume, 1.0f, 0.0f, Attenuation);
	}
}

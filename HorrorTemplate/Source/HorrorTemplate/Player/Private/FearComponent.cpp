// Copyright Epic Games, Inc. All Rights Reserved.

#include "FearComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Components/AudioComponent.h"
#include "Components/PostProcessComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Sound/SoundBase.h"
#include "HorrorCameraLibrary.h"
#include "HorrorCameraShakes.h"
#include "HorrorSettings.h"

UFearComponent::UFearComponent()
{
	// ticks only while the shown fear moves towards its target
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// default look at full fear; any FPostProcessSettings field can be ticked in the editor
	FearPostProcess.bOverride_VignetteIntensity = true;
	FearPostProcess.VignetteIntensity = 1.0f;

	FearPostProcess.bOverride_SceneFringeIntensity = true;
	FearPostProcess.SceneFringeIntensity = 3.0f;

	FearPostProcess.bOverride_FilmGrainIntensity = true;
	FearPostProcess.FilmGrainIntensity = 0.5f;

	FearPostProcess.bOverride_ColorSaturation = true;
	FearPostProcess.ColorSaturation = FVector4(0.6, 0.6, 0.6, 1.0);

	FearShake = UHorrorShake_Fear::StaticClass();
}

UFearComponent* UFearComponent::GetPlayerFear(const UObject* WorldContextObject, int32 PlayerIndex)
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, PlayerIndex);
	return Pawn ? Pawn->FindComponentByClass<UFearComponent>() : nullptr;
}

void UFearComponent::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(HeartbeatSound, &UHorrorProjectSettings::HeartbeatSound);

	AActor* Owner = GetOwner();

	// unbound volume on the pawn, blended in by fear on top of the level's post process
	PostProcess = NewObject<UPostProcessComponent>(Owner, TEXT("FearPostProcess"));
	PostProcess->SetupAttachment(Owner->GetRootComponent());
	PostProcess->bUnbound = true;
	PostProcess->Priority = PostProcessPriority;
	PostProcess->Settings = FearPostProcess;
	PostProcess->BlendWeight = 0.0f;
	PostProcess->RegisterComponent();

	// a loaded BaseFear may already be in place
	SpikeFear = 0.0f;
	CurrentFear = GetTargetFear();
	ApplyFear();
}

void UFearComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Heartbeat)
	{
		Heartbeat->Stop();
	}

	if (ShakeInstance)
	{
		UHorrorCameraLibrary::StopCameraShake(this, ShakeInstance, true);
		ShakeInstance = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UFearComponent::SetBaseFear(float NewBaseFear)
{
	BaseFear = FMath::Clamp(NewBaseFear, 0.0f, 1.0f);
	WakeUp();
}

void UFearComponent::AddFear(float Amount)
{
	SpikeFear = FMath::Clamp(SpikeFear + Amount, 0.0f, 1.0f);
	WakeUp();
}

void UFearComponent::ClearFear()
{
	BaseFear = 0.0f;
	SpikeFear = 0.0f;
	WakeUp();
}

void UFearComponent::WakeUp()
{
	SetComponentTickEnabled(true);
}

void UFearComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	SpikeFear = FMath::Max(SpikeFear - SpikeDecayPerSecond * DeltaTime, 0.0f);

	const float Target = GetTargetFear();
	float NewFear = FMath::FInterpTo(CurrentFear, Target, DeltaTime, Target > CurrentFear ? RiseSpeed : FallSpeed);

	if (FMath::Abs(NewFear - Target) < 0.002f)
	{
		NewFear = Target;
	}

	if (NewFear != CurrentFear)
	{
		CurrentFear = NewFear;
		ApplyFear();
		OnFearChanged.Broadcast(CurrentFear);
	}

	// settled: sleep until the next change
	if (SpikeFear <= 0.0f && CurrentFear == Target)
	{
		SetComponentTickEnabled(false);
	}
}

void UFearComponent::ApplyFear()
{
	if (PostProcess)
	{
		PostProcess->BlendWeight = CurrentFear;
	}

	if (FearParameterCollection)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, FearParameterCollection, FearParameterName, CurrentFear);
	}

	// heartbeat: silent at the threshold, HeartbeatMaxVolume at full fear
	if (HeartbeatSound)
	{
		const float Range = FMath::Max(1.0f - HeartbeatThreshold, KINDA_SMALL_NUMBER);
		const float Volume = FMath::Clamp((CurrentFear - HeartbeatThreshold) / Range, 0.0f, 1.0f) * HeartbeatMaxVolume;

		if (Volume > 0.01f)
		{
			if (!Heartbeat)
			{
				// kept around (no auto destroy), only stopped and restarted
				Heartbeat = UGameplayStatics::SpawnSound2D(this, HeartbeatSound, Volume, 1.0f, 0.0f, nullptr, false, /*bAutoDestroy*/ false);
			}
			else
			{
				Heartbeat->SetVolumeMultiplier(Volume);

				if (!Heartbeat->IsPlaying())
				{
					Heartbeat->Play();
				}
			}
		}
		else if (Heartbeat && Heartbeat->IsPlaying())
		{
			Heartbeat->Stop();
		}
	}

	// looping shake with hysteresis; its scale follows fear (and the global shake intensity)
	if (FearShake)
	{
		if (ShakeInstance && (!ShakeInstance->IsActive() || CurrentFear < ShakeStopFear))
		{
			if (ShakeInstance->IsActive())
			{
				UHorrorCameraLibrary::StopCameraShake(this, ShakeInstance, false);
			}

			ShakeInstance = nullptr;
		}

		if (!ShakeInstance && CurrentFear >= ShakeStartFear)
		{
			ShakeInstance = UHorrorCameraLibrary::PlayCameraShake(this, FearShake, CurrentFear);
		}
		else if (ShakeInstance)
		{
			ShakeInstance->ShakeScale = CurrentFear * UHorrorCameraLibrary::GetCameraShakeIntensity();
		}
	}
}

void UFearComponent::OnSaveDataLoaded_Implementation()
{
	// spikes aren't saved; the loaded game starts at its base fear
	SpikeFear = 0.0f;
	CurrentFear = GetTargetFear();

	ApplyFear();
	OnFearChanged.Broadcast(CurrentFear);
}

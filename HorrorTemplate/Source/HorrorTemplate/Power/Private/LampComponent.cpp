// Copyright Epic Games, Inc. All Rights Reserved.

#include "LampComponent.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "HorrorSettings.h"
#include "PowerSubsystem.h"

ULampComponent::ULampComponent()
{
	// ticks only while flickering
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void ULampComponent::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(FlickerSound, &UHorrorProjectSettings::LampFlickerSound);
	HorrorDefaultSounds::Fill(HumSound, &UHorrorProjectSettings::LampHumSound);

	AActor* Owner = GetOwner();

	// every light of the lamp, with its designed intensity
	TInlineComponentArray<ULightComponent*> LightComponents(Owner);
	for (ULightComponent* Light : LightComponents)
	{
		Lights.Add({ Light, Light->Intensity });
	}

	// glowing materials: only slots whose material has the emissive parameter
	if (!EmissiveParameterName.IsNone())
	{
		TInlineComponentArray<UPrimitiveComponent*> Primitives(Owner);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			for (int32 Index = 0; Index < Primitive->GetNumMaterials(); ++Index)
			{
				UMaterialInterface* Material = Primitive->GetMaterial(Index);
				float Value = 0.0f;
				if (Material && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(EmissiveParameterName), Value))
				{
					if (UMaterialInstanceDynamic* Dynamic = Primitive->CreateDynamicMaterialInstance(Index, Material))
					{
						DynamicMaterials.Add(Dynamic);
						Glows.Add({ Dynamic, Value });
					}
				}
			}
		}
	}

	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		CircuitHandle = Power->OnCircuitPowerChanged.AddUObject(this, &ThisClass::HandleCircuitChanged);
		bWasPowered = Power->IsCircuitPowered(Circuit);
	}

	// a light switch that began play first has already set the state
	if (!bSwitchSetBeforePlay)
	{
		bSwitchedOn = bStartSwitchedOn;
	}

	bInitialized = true;
	UpdateLit(true, true);
}

void ULampComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->OnCircuitPowerChanged.Remove(CircuitHandle);
	}

	if (HumComponent)
	{
		HumComponent->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

void ULampComponent::SetSwitchedOn(bool bOn, bool bInstant)
{
	bSwitchedOn = bOn;

	if (!bInitialized)
	{
		bSwitchSetBeforePlay = true;
		return;
	}

	UpdateLit(bInstant);
}

void ULampComponent::SetBurntOut(bool bNewBurntOut)
{
	bBurntOut = bNewBurntOut;
	bBurnOutAfterFlicker = false;

	if (bInitialized)
	{
		UpdateLit(true);
	}
}

void ULampComponent::SetBroken(bool bNewBroken)
{
	bBroken = bNewBroken;

	if (!bInitialized)
	{
		return;
	}

	if (bBroken && bLit && !bFlickering)
	{
		StartFlicker(-1.0f, false);
	}
	else if (!bBroken && bFlickering && FlickerRemaining < 0.0f)
	{
		StopFlicker();
		ApplyBrightness(bLit ? 1.0f : 0.0f);
	}
}

void ULampComponent::Flicker(float Duration, bool bBurnOut)
{
	if (!bLit || Duration <= 0.0f)
	{
		return;
	}

	bBurnOutAfterFlicker = bBurnOut;
	StartFlicker(Duration, bBurnOut);
}

void ULampComponent::HandleCircuitChanged(FGameplayTag ChangedCircuit, bool bPowered, bool bInstant)
{
	if (bInitialized)
	{
		UpdateLit(bInstant);
	}
}

void ULampComponent::UpdateLit(bool bInstant, bool bForce)
{
	const UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	const bool bPowered = !Power || Power->IsCircuitPowered(Circuit);
	const bool bPowerChanged = bPowered != bWasPowered;
	bWasPowered = bPowered;

	const bool bNewLit = bSwitchedOn && bPowered && !bBurntOut;
	if (bNewLit == bLit && !bForce)
	{
		return;
	}

	const bool bChanged = bNewLit != bLit;
	bLit = bNewLit;
	bBurnOutAfterFlicker = false;

	if (bChanged)
	{
		OnLitChanged.Broadcast(bLit);
	}

	// power cut: sputter, then dark. Power back: a short sputter, then on. A switch just clicks
	if (!bInstant && bPowerChanged && bSwitchedOn && !bBurntOut)
	{
		const float Sputter = bLit ? PowerOnFlickerTime : PowerLossFlickerTime;
		if (Sputter > 0.0f)
		{
			StartFlicker(Sputter, !bLit);
			return;
		}
	}

	StopFlicker();
	ApplyBrightness(bLit ? 1.0f : 0.0f);

	if (bLit && bBroken)
	{
		StartFlicker(-1.0f, false);
	}
}

void ULampComponent::StartFlicker(float Duration, bool bEndDark)
{
	bFlickering = true;
	bFlickerEndDark = bEndDark;
	FlickerRemaining = Duration;
	StepRemaining = 0.0f;
	SetComponentTickEnabled(true);

	if (FlickerSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FlickerSound, GetOwner()->GetActorLocation());
	}
}

void ULampComponent::StopFlicker()
{
	bFlickering = false;
	FlickerRemaining = 0.0f;
	SetComponentTickEnabled(false);
}

void ULampComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bFlickering)
	{
		SetComponentTickEnabled(false);
		return;
	}

	// a timed flicker runs out; a broken lamp's endless one stops once it is no longer lit or broken
	const bool bEndless = FlickerRemaining < 0.0f;
	if (!bEndless)
	{
		FlickerRemaining -= DeltaTime;
	}

	if ((!bEndless && FlickerRemaining <= 0.0f) || (bEndless && (!bLit || !bBroken)))
	{
		const bool bEndDark = bFlickerEndDark;
		StopFlicker();

		if (bBurnOutAfterFlicker)
		{
			bBurnOutAfterFlicker = false;
			bBurntOut = true;
			if (bLit)
			{
				bLit = false;
				OnLitChanged.Broadcast(false);
			}
		}

		ApplyBrightness(bEndDark || !bLit ? 0.0f : 1.0f);

		// a broken lamp keeps going after a timed sputter
		if (bLit && bBroken && !bEndless)
		{
			StartFlicker(-1.0f, false);
		}
		return;
	}

	// hold each flicker state for a random short time
	StepRemaining -= DeltaTime;
	if (StepRemaining <= 0.0f)
	{
		StepRemaining = FMath::FRandRange(FlickerStepMin, FMath::Max(FlickerStepMin, FlickerStepMax));

		const bool bDark = FMath::FRand() < FlickerDarkChance;
		ApplyBrightness(bDark ? FMath::FRandRange(0.0f, 0.12f) : FMath::FRandRange(0.55f, 1.0f));
	}
}

void ULampComponent::ApplyBrightness(float Brightness)
{
	const bool bVisible = Brightness > KINDA_SMALL_NUMBER;

	for (const FLampLight& Entry : Lights)
	{
		if (ULightComponent* Light = Entry.Light.Get())
		{
			Light->SetVisibility(bVisible);
			Light->SetIntensity(Entry.Intensity * Brightness);
		}
	}

	for (const FLampGlow& Entry : Glows)
	{
		if (UMaterialInstanceDynamic* Material = Entry.Material.Get())
		{
			Material->SetScalarParameterValue(EmissiveParameterName, Entry.Value * Brightness);
		}
	}

	UpdateHum(Brightness);
}

void ULampComponent::UpdateHum(float Brightness)
{
	if (!HumSound)
	{
		return;
	}

	// a dark flicker step keeps the loop running (quiet); dark for good stops it
	const float Volume = HumVolume * FMath::Clamp(Brightness, 0.0f, 1.0f);
	if (Volume <= KINDA_SMALL_NUMBER && !bFlickering)
	{
		if (HumComponent && HumComponent->IsPlaying())
		{
			HumComponent->Stop();
		}
		return;
	}

	if (!HumComponent)
	{
		const AActor* LampActor = GetOwner();
		USceneComponent* Root = LampActor ? LampActor->GetRootComponent() : nullptr;
		if (Root)
		{
			HumComponent = UGameplayStatics::SpawnSoundAttached(HumSound, Root, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
				/*bStopWhenAttachedToDestroyed*/ true, FMath::Max(Volume, 0.01f), 1.0f, 0.0f, nullptr, nullptr, /*bAutoDestroy*/ false);
		}
		return;
	}

	HumComponent->SetVolumeMultiplier(FMath::Max(Volume, 0.01f));
	if (!HumComponent->IsPlaying())
	{
		HumComponent->Play();
	}
}

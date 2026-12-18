// Copyright Epic Games, Inc. All Rights Reserved.


#include "LightItem.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HorrorSettings.h"
#include "Engine/World.h"
#include "TimerManager.h"

FName ALightItem::LightComponentName(TEXT("LightComponent"));

ALightItem::ALightItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	LightComponent = CreateDefaultSubobject<UPointLightComponent>(LightComponentName);
	LightComponent->SetupAttachment(GetMesh());
	LightComponent->SetVisibility(false);
}

void ALightItem::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the battery drain timer
	GetWorld()->GetTimerManager().ClearTimer(BatteryDrainTimer);
}

void ALightItem::UseItem()
{
	const bool bWasOn = IsOn();
	bWasOn ? TurnOff() : TurnOn();

	// the player's click (not loads, stashing or a flat battery)
	if (IsOn() != bWasOn)
	{
		HorrorDefaultSounds::Fill(TurnOnSound, &UHorrorProjectSettings::FlashlightOnSound);
		HorrorDefaultSounds::Fill(TurnOffSound, &UHorrorProjectSettings::FlashlightOffSound);

		if (USoundBase* ClickSound = IsOn() ? TurnOnSound : TurnOffSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
		}
	}
}

void ALightItem::OnStashed()
{
	TurnOff();

	Super::OnStashed();
}

void ALightItem::OnItemStateRestored()
{
	// the saved values were written straight into the members, so the light component and
	// the drain timer don't match them yet: reset to off, then switch on through the normal path
	const bool bShouldBeOn = bIsOn && (bIsInfinite || BatteryLevel > 0.0f);

	bIsOn = false;
	LightComponent->SetVisibility(false);
	GetWorld()->GetTimerManager().ClearTimer(BatteryDrainTimer);

	if (bShouldBeOn)
	{
		TurnOn();
	}

	Super::OnItemStateRestored();
}

void ALightItem::TurnOn()
{
	if (bIsOn)
	{
		return;
	}

	bIsOn = true;
	LightComponent->SetVisibility(true);

	// only drain the battery if it isn't infinite and there's charge left to drain
	if (!bIsInfinite && BatteryLevel > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(BatteryDrainTimer, this, &ALightItem::BatteryDrainTick, BatteryDrainTickInterval, true);
	}
}

void ALightItem::TurnOff()
{
	if (!bIsOn)
	{
		return;
	}

	bIsOn = false;
	LightComponent->SetVisibility(false);

	GetWorld()->GetTimerManager().ClearTimer(BatteryDrainTimer);
}

void ALightItem::RechargeBattery(float Amount)
{
	// a flat light is already off (BatteryDrainTick), so the next TurnOn starts the drain timer again
	BatteryLevel = FMath::Clamp(BatteryLevel + Amount, 0.0f, 100.0f);
}

void ALightItem::BatteryDrainTick()
{
	const float DrainThisTick = (100.0f / BatteryLifeSeconds) * BatteryDrainTickInterval;
	BatteryLevel = FMath::Max(BatteryLevel - DrainThisTick, 0.0f);

	if (IsBatteryLow())
	{
		LowBatteryResponse();
	}

	// out of charge - switch off
	if (BatteryLevel <= 0.0f)
	{
		TurnOff();
	}
}

void ALightItem::LowBatteryResponse()
{
	// implemented by subclasses, e.g. AFlashlightItem, to flicker the light
}

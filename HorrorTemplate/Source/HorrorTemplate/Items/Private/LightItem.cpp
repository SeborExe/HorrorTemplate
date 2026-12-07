// Copyright Epic Games, Inc. All Rights Reserved.


#include "LightItem.h"
#include "Components/PointLightComponent.h"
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
	IsOn() ? TurnOff() : TurnOn();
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

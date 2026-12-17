// Copyright Epic Games, Inc. All Rights Reserved.

#include "LightSwitch.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorSettings.h"
#include "LampComponent.h"

#define LOCTEXT_NAMESPACE "LightSwitch"

ALightSwitch::ALightSwitch()
{
	SwitchMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwitchMesh"));
	SetRootComponent(SwitchMesh);

	OnText = LOCTEXT("TurnOff", "Turn off");
	OffText = LOCTEXT("TurnOn", "Turn on");
}

void ALightSwitch::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(ClickSound, &UHorrorProjectSettings::LightSwitchClickSound);

	ApplyToLamps(true);
	BP_OnSwitchToggled(bIsOn, true);
}

void ALightSwitch::OnSaveDataLoaded_Implementation()
{
	// may come before or after BeginPlay; the lamps take the state either way
	ApplyToLamps(true);
	BP_OnSwitchToggled(bIsOn, true);

	Super::OnSaveDataLoaded_Implementation();
}

FText ALightSwitch::GetInteractionText_Implementation() const
{
	if (IsLocked())
	{
		return Super::GetInteractionText_Implementation();
	}

	const FText& StateText = bIsOn ? OnText : OffText;
	return StateText.IsEmpty() ? InteractionText : StateText;
}

void ALightSwitch::PerformInteract(APlayerController* InteractingController)
{
	SetSwitchOn(!bIsOn);

	Super::PerformInteract(InteractingController);
}

void ALightSwitch::SetSwitchOn(bool bOn, bool bInstant)
{
	if (bOn == bIsOn)
	{
		return;
	}

	bIsOn = bOn;

	if (!bInstant && ClickSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ClickSound, GetActorLocation());
	}

	ApplyToLamps(bInstant);
	BP_OnSwitchToggled(bIsOn, bInstant);
}

void ALightSwitch::ApplyToLamps(bool bInstant)
{
	for (AActor* Lamp : Lamps)
	{
		if (!IsValid(Lamp))
		{
			continue;
		}

		TInlineComponentArray<ULampComponent*> LampComponents(Lamp);
		for (ULampComponent* LampComponent : LampComponents)
		{
			LampComponent->SetSwitchedOn(bIsOn, bInstant);
		}
	}
}

#undef LOCTEXT_NAMESPACE

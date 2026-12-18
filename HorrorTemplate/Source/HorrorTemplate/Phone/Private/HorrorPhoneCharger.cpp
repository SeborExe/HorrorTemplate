// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorPhoneCharger.h"
#include "HorrorPhoneComponent.h"
#include "HorrorSettings.h"
#include "PowerSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "HorrorPhoneCharger"

AHorrorPhoneCharger::AHorrorPhoneCharger()
{
	// the light follows the battery; a few times a second is plenty
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	ChargerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChargerMesh"));
	SetRootComponent(ChargerMesh);

	PhoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PhoneMesh"));
	PhoneMesh->SetupAttachment(ChargerMesh);
	PhoneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PhoneMesh->SetVisibility(false);

	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(ChargerMesh);
	StatusLight->SetAttenuationRadius(40.0f);
	StatusLight->SetCastShadows(false);
	StatusLight->SetVisibility(false);

	PlaceText = LOCTEXT("Place", "Charge phone");
	TakeText = LOCTEXT("Take", "Take phone ({0}%)");
	TakeNoPowerText = LOCTEXT("TakeNoPower", "Take phone (no power)");
}

void AHorrorPhoneCharger::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slot: the default from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(PlugSound, &UHorrorProjectSettings::PhoneChargerSound);

	// a charger ticked to start with the phone takes it in Tick (the player controller may come later)
	UpdateVisuals();
}

void AHorrorPhoneCharger::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// the phone belongs here (start state, a load) but the phone component doesn't know yet
	if (bHoldsPhone)
	{
		UHorrorPhoneComponent* PhoneComponent = FindPhoneComponent();
		if (PhoneComponent && PhoneComponent->GetCharger() != this)
		{
			if (PhoneComponent->GetCharger() != nullptr)
			{
				// it lies on another charger: not here
				bHoldsPhone = false;
				BP_OnPhoneChanged(false);
			}
			else if (PhoneComponent->IsPhoneAvailable())
			{
				// may refuse during a call: tried again next tick
				PhoneComponent->PlaceOnCharger(this, /*bInstant*/ true);
			}
		}
	}

	UpdateVisuals();
}

UHorrorPhoneComponent* AHorrorPhoneCharger::FindPhoneComponent(const APlayerController* InteractingController) const
{
	const APlayerController* PlayerController = InteractingController;
	if (!PlayerController)
	{
		const UWorld* World = GetWorld();
		PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	}

	return PlayerController ? PlayerController->FindComponentByClass<UHorrorPhoneComponent>() : nullptr;
}

bool AHorrorPhoneCharger::IsPowered() const
{
	const UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	return !Power || Power->IsCircuitPowered(PowerCircuit);
}

FText AHorrorPhoneCharger::GetInteractionText_Implementation() const
{
	if (IsLocked())
	{
		return Super::GetInteractionText_Implementation();
	}

	if (!bHoldsPhone)
	{
		return PlaceText.IsEmpty() ? InteractionText : PlaceText;
	}

	if (!IsPowered())
	{
		return TakeNoPowerText;
	}

	const UHorrorPhoneComponent* PhoneComponent = FindPhoneComponent();
	const int32 Percent = PhoneComponent ? FMath::FloorToInt(PhoneComponent->GetBatteryLevel()) : 0;
	return FText::Format(TakeText, FText::AsNumber(Percent));
}

bool AHorrorPhoneCharger::IsInteractionAvailable_Implementation() const
{
	if (bHoldsPhone)
	{
		return true;
	}

	// something to put here: the player has the phone and it isn't on another charger
	const UHorrorPhoneComponent* PhoneComponent = FindPhoneComponent();
	return PhoneComponent && PhoneComponent->IsPhoneAvailable() && !PhoneComponent->IsOnCharger();
}

void AHorrorPhoneCharger::PerformInteract(APlayerController* InteractingController)
{
	ApplyPhoneOnCharger(FindPhoneComponent(InteractingController), !bHoldsPhone, /*bInstant*/ false);

	Super::PerformInteract(InteractingController);
}

bool AHorrorPhoneCharger::SetPhoneOnCharger(bool bOnCharger)
{
	if (bOnCharger == bHoldsPhone)
	{
		return true;
	}

	return ApplyPhoneOnCharger(FindPhoneComponent(), bOnCharger, /*bInstant*/ true);
}

bool AHorrorPhoneCharger::ApplyPhoneOnCharger(UHorrorPhoneComponent* PhoneComponent, bool bOnCharger, bool bInstant)
{
	if (!PhoneComponent)
	{
		return false;
	}

	if (bOnCharger)
	{
		// refused in a call, without the phone
		if (!PhoneComponent->PlaceOnCharger(this, bInstant))
		{
			return false;
		}
	}
	else if (PhoneComponent->GetCharger() == this)
	{
		PhoneComponent->TakeFromCharger();
	}

	bHoldsPhone = bOnCharger;

	if (!bInstant && PlugSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PlugSound, GetActorLocation());
	}

	UpdateVisuals();
	BP_OnPhoneChanged(bHoldsPhone);
	return true;
}

void AHorrorPhoneCharger::OnSaveDataLoaded_Implementation()
{
	// the saved state wins over what the phone component held before the load (Tick puts the phone back here)
	if (!bHoldsPhone)
	{
		UHorrorPhoneComponent* PhoneComponent = FindPhoneComponent();
		if (PhoneComponent && PhoneComponent->GetCharger() == this)
		{
			PhoneComponent->TakeFromCharger();
		}
	}

	UpdateVisuals();
	BP_OnPhoneChanged(bHoldsPhone);

	Super::OnSaveDataLoaded_Implementation();
}

void AHorrorPhoneCharger::UpdateVisuals()
{
	// both setters do nothing when the visibility doesn't change
	PhoneMesh->SetVisibility(bHoldsPhone);

	const bool bLightOn = IsCharging();
	StatusLight->SetVisibility(bLightOn);

	if (bLightOn)
	{
		const UHorrorPhoneComponent* PhoneComponent = FindPhoneComponent();
		const bool bFull = PhoneComponent && PhoneComponent->GetBatteryLevel() >= 100.0f;
		StatusLight->SetLightColor(bFull ? FullColor : ChargingColor);
	}
}

#undef LOCTEXT_NAMESPACE

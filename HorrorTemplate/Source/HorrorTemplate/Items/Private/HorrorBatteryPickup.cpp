// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorBatteryPickup.h"
#include "HorrorPhoneComponent.h"
#include "HorrorSettings.h"
#include "InventoryComponent.h"
#include "ItemBase.h"
#include "LightItem.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "HorrorBatteryPickup"

AHorrorBatteryPickup::AHorrorBatteryPickup()
{
	BatteryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BatteryMesh"));
	SetRootComponent(BatteryMesh);

	InteractionText = LOCTEXT("Take", "Take batteries");

	// said every time the player tries while nothing needs them
	DeniedComment.Line.Text = LOCTEXT("NotNeeded", "I don't need these yet.");
	DeniedComment.bOnlyOnce = false;
}

void AHorrorBatteryPickup::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slot: the default from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(PickupSound, &UHorrorProjectSettings::ItemPickupSound);

	if (bUsedUp)
	{
		ApplyUsedUp();
	}
}

bool AHorrorBatteryPickup::IsInteractionAvailable_Implementation() const
{
	return !bUsedUp;
}

ALightItem* AHorrorBatteryPickup::FindLightToCharge(const APlayerController* InteractingController) const
{
	const UInventoryComponent* Inventory = InteractingController ? InteractingController->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!bChargesFlashlight || !Inventory)
	{
		return nullptr;
	}

	// the emptiest battery that isn't full
	ALightItem* Best = nullptr;
	for (AItemBase* Item : Inventory->GetItems())
	{
		ALightItem* LightItem = Cast<ALightItem>(Item);
		if (LightItem && !LightItem->IsInfinite() && LightItem->GetBatteryLevel() < 100.0f
			&& (!Best || LightItem->GetBatteryLevel() < Best->GetBatteryLevel()))
		{
			Best = LightItem;
		}
	}
	return Best;
}

bool AHorrorBatteryPickup::CanChargePhone(const APlayerController* InteractingController) const
{
	const UHorrorPhoneComponent* PhoneComponent = InteractingController ? InteractingController->FindComponentByClass<UHorrorPhoneComponent>() : nullptr;
	return bChargesPhone && PhoneComponent && PhoneComponent->IsPhoneAvailable() && PhoneComponent->GetBatteryLevel() < 100.0f;
}

bool AHorrorBatteryPickup::IsInteractionRefused(const APlayerController* InteractingController) const
{
	return bUsedUp || (!FindLightToCharge(InteractingController) && !CanChargePhone(InteractingController));
}

void AHorrorBatteryPickup::PerformInteract(APlayerController* InteractingController)
{
	if (ALightItem* LightItem = FindLightToCharge(InteractingController))
	{
		LightItem->RechargeBattery(ChargeAmount);
	}

	if (CanChargePhone(InteractingController))
	{
		if (UHorrorPhoneComponent* PhoneComponent = InteractingController->FindComponentByClass<UHorrorPhoneComponent>())
		{
			PhoneComponent->SetBatteryLevel(PhoneComponent->GetBatteryLevel() + ChargeAmount);
		}
	}

	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}

	bUsedUp = true;
	ApplyUsedUp();

	Super::PerformInteract(InteractingController);
}

void AHorrorBatteryPickup::OnSaveDataLoaded_Implementation()
{
	if (bUsedUp)
	{
		ApplyUsedUp();
	}

	Super::OnSaveDataLoaded_Implementation();
}

void AHorrorBatteryPickup::ApplyUsedUp()
{
	SetInteractionHighlight_Implementation(false);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

#undef LOCTEXT_NAMESPACE

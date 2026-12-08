// Copyright Epic Games, Inc. All Rights Reserved.

#include "DoorBolt.h"
#include "Components/StaticMeshComponent.h"
#include "DoorActor.h"

#define LOCTEXT_NAMESPACE "DoorBolt"

ADoorBolt::ADoorBolt()
{
	BoltMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoltMesh"));
	SetRootComponent(BoltMesh);

	LockText = LOCTEXT("Lock", "Lock");
	UnlockText = LOCTEXT("Unlock", "Unlock");
}

FText ADoorBolt::GetInteractionText_Implementation() const
{
	if (!Door)
	{
		return FText::GetEmpty();
	}

	if (!Door->IsClosed())
	{
		return DoorOpenText;
	}

	return Door->IsBolted() ? UnlockText : LockText;
}

bool ADoorBolt::IsInteractionAvailable_Implementation() const
{
	return Door && (Door->IsClosed() || !DoorOpenText.IsEmpty());
}

void ADoorBolt::PerformInteract(APlayerController* InteractingController)
{
	// only a shut door can be bolted or unbolted
	if (Door && Door->IsClosed())
	{
		Door->SetBolted(!Door->IsBolted());
		BP_OnBoltToggled(Door->IsBolted());
	}

	Super::PerformInteract(InteractingController);
}

#undef LOCTEXT_NAMESPACE

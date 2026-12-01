// Copyright Epic Games, Inc. All Rights Reserved.

#include "ItemEquippable.h"
#include "InteractableInterface.h"
#include "HorrorTemplateCharacter.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"

AItemEquippable::AItemEquippable(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void AItemEquippable::UseItem()
{
}

void AItemEquippable::OnEquipped(EItemEquipHand Hand)
{
	BP_OnEquipped(Hand);
}

void AItemEquippable::OnUnequipped()
{
	BP_OnUnequipped();
}

AActor* AItemEquippable::TraceForInteractable(float TraceDistance, TEnumAsByte<ECollisionChannel> TraceChannel) const
{
	const AHorrorTemplateCharacter* Character = Cast<AHorrorTemplateCharacter>(GetOwner());
	UCameraComponent* Camera = Character ? Character->GetFirstPersonCameraComponent() : nullptr;
	UWorld* World = GetWorld();

	if (!Camera || !World)
	{
		return nullptr;
	}

	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * TraceDistance;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(GetOwner());

	FHitResult Hit;
	World->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, QueryParams);

	// Implements<> also finds Blueprint-implemented interfaces, unlike a Cast to the I-class
	AActor* HitActor = Hit.GetActor();
	return (HitActor && HitActor->Implements<UInteractableInterface>()) ? HitActor : nullptr;
}

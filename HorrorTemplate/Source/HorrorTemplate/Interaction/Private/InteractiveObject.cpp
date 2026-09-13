// Copyright Epic Games, Inc. All Rights Reserved.


#include "InteractiveObject.h"

AInteractiveObject::AInteractiveObject()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AInteractiveObject::OnInteract(APlayerController* InteractingController)
{
	// Base implementation intentionally empty; subclasses implement specific behaviour.
}

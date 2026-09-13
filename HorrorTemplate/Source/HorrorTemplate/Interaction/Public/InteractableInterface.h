// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "InteractableInterface.generated.h"

class APlayerController;

// This class does not need to be modified.
UINTERFACE(MinimalAPI)
class UInteractableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Common interface for actors the player can interact with directly in the world
 *  (doors, levers, switches, ...). See AInteractiveObject for the base implementation.
 */
class HORRORTEMPLATE_API IInteractableInterface
{
	GENERATED_BODY()

public:

	/** Called when the player interacts with this actor */
	virtual void OnInteract(APlayerController* InteractingController) = 0;
};

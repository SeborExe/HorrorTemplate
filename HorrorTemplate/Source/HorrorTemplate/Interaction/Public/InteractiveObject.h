// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "InteractiveObject.generated.h"

class APlayerController;

/**
 *  Abstract base class for world actors the player interacts with directly
 *  (doors, levers, switches, ...) - as opposed to AItemBase, which is picked up
 *  / inspected through UInteractionComponent.
 *  Implements IInteractableInterface; subclasses override OnInteract to provide
 *  the actual behaviour.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AInteractiveObject : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:

	/** Constructor */
	AInteractiveObject();

	/** Called by the player when interacting with this object */
	virtual void OnInteract(APlayerController* InteractingController) override;
};

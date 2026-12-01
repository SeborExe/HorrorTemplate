// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "InteractableInterface.generated.h"

class APlayerController;

// This class does not need to be modified.
UINTERFACE(MinimalAPI, Blueprintable)
class UInteractableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Common interface for actors the player can interact with directly in the world
 *  (doors, levers, switches, ...). See AInteractiveObject for the base implementation.
 *
 *  Every function is a BlueprintNativeEvent, so the interface can be implemented in
 *  C++ (override the *_Implementation functions) or in any Blueprint (Class Settings ->
 *  Interfaces). Always call through IInteractableInterface::Execute_*, and test with
 *  Actor->Implements<UInteractableInterface>() rather than a Cast to the I-class,
 *  which misses Blueprint implementations.
 */
class HORRORTEMPLATE_API IInteractableInterface
{
	GENERATED_BODY()

public:

	/** Called when the player interacts with this actor */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction")
	void OnInteract(APlayerController* InteractingController);

	/** Called when this actor gains or loses interaction focus (under the crosshair), to toggle an outline or similar */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction")
	void SetInteractionHighlight(bool bHighlighted);

	/** Short text for the interaction prompt, e.g. "Open" or "Locked" */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction")
	FText GetInteractionText() const;
};

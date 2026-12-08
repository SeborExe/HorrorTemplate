// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InteractiveObject.h"
#include "DoorBolt.generated.h"

class ADoorActor;
class UStaticMeshComponent;

/**
 *  A bolt / lock on the inside of a door: E bolts or unbolts the linked door while it is shut.
 *  A bolted door can't be opened from either side (it rattles), so the player locks themselves in
 *  and has to slide the bolt back to get out.
 *
 *  Place it next to the door on the inside, set Door, give BoltMesh a mesh.
 *  The door keeps the bolted state (and saves it); the bolt only shows and changes it.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API ADoorBolt : public AInteractiveObject
{
	GENERATED_BODY()

public:

	ADoorBolt();

	// IInteractableInterface
	virtual FText GetInteractionText_Implementation() const override;

	// AInteractiveObject: no door, or an open door with no DoorOpenText = nothing to do
	virtual bool IsInteractionAvailable_Implementation() const override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BoltMesh;

	/** The door this bolt locks */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Bolt")
	TObjectPtr<ADoorActor> Door;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bolt|Text")
	FText LockText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bolt|Text")
	FText UnlockText;

	/** Prompt while the door is open (it has to be shut first). Empty = no prompt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bolt|Text")
	FText DoorOpenText;

	/** The bolt moved: animate the bolt mesh here. bIsBolted = the door is now bolted */
	UFUNCTION(BlueprintImplementableEvent, Category = "Bolt", meta = (DisplayName = "Bolt Toggled"))
	void BP_OnBoltToggled(bool bIsBolted);

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;
};

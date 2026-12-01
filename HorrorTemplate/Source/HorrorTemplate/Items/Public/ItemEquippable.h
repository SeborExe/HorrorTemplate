// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ItemBase.h"
#include "Engine/EngineTypes.h"
#include "ItemEquippable.generated.h"

/**
 *  Item that can be equipped into a hand slot, e.g. a flashlight.
 *  Can also be inspected and picked up.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AItemEquippable : public AItemBase
{
	GENERATED_BODY()

protected:

	/**
	 *  Skeletal socket this item attaches to when equipped. Author the socket on the
	 *  character's first person mesh to control exactly how the item sits in the hand.
	 *  Leave as None to fall back to the inventory's default hand socket.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Equip")
	FName SocketName;

	/** Relative scale applied to the item while it's equipped in a hand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Equip")
	FVector HandScale = FVector::OneVector;

public:

	/** Constructor. Forwards the object initializer so subclasses can override subobject classes */
	AItemEquippable(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool CanBeInspected() const override { return true; }
	virtual bool CanBePickedUp() const override { return true; }
	virtual bool CanBeEquipped() const override { return true; }

	/** Returns the equip socket, or NAME_None to use the default hand socket */
	UFUNCTION(BlueprintPure, Category="Item|Equip")
	FName GetSocketName() const { return SocketName; }

	/** Returns the relative scale to use while equipped */
	UFUNCTION(BlueprintPure, Category="Item|Equip")
	FVector GetHandScale() const { return HandScale; }

	/**
	 *  Activates the item's primary use, e.g. toggling a flashlight on/off.
	 *  Bound to the mouse button matching the hand this item is equipped in.
	 *  Empty by default; subclasses override it for their own behavior.
	 */
	UFUNCTION(BlueprintCallable, Category="Item|Equip")
	virtual void UseItem();

	/** Called by the inventory right after the item is attached to a hand */
	virtual void OnEquipped(EItemEquipHand Hand);

	/** Called by the inventory right before the item is taken out of a hand and stashed */
	virtual void OnUnequipped();

protected:

	/** Passes equip to Blueprint for extra feedback (sound, animation) */
	UFUNCTION(BlueprintImplementableEvent, Category="Item|Equip", meta = (DisplayName = "OnEquipped"))
	void BP_OnEquipped(EItemEquipHand Hand);

	/** Passes unequip to Blueprint for extra feedback (sound, animation) */
	UFUNCTION(BlueprintImplementableEvent, Category="Item|Equip", meta = (DisplayName = "OnUnequipped"))
	void BP_OnUnequipped();

	/**
	 *  Traces from the owner's first person camera and returns the hit actor if it
	 *  implements IInteractableInterface (in C++ or Blueprint), null otherwise.
	 *  Call IInteractableInterface::Execute_* on the result.
	 *  For items that act on something else when used, e.g. a frying pan placed into a
	 *  stove that's in range and under the crosshair.
	 */
	AActor* TraceForInteractable(float TraceDistance = 250.0f, TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility) const;
};

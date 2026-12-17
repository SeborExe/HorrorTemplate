// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ItemTypes.h"
#include "MonologueTypes.h"
#include "SaveKitSaveable.h"
#include "ItemBase.generated.h"

class UStaticMeshComponent;
class UPrimitiveComponent;
class USoundBase;

/**
 *  Abstract base class for every item.
 *  Provides the descriptive data (FItemData), an identifying gameplay tag and a
 *  mesh root that can be highlighted through the Custom Depth buffer for an
 *  outline effect.
 *  Subclasses declare what the player can do with the item by overriding
 *  CanBeInspected / CanBePickedUp / CanBeEquipped:
 *   - AItemEquippable  inspect + pick up + equip   (e.g. flashlight)
 *   - AItemUsable      inspect + pick up           (e.g. key)
 *   - AItemInspectable inspect only                (view-only prop)
 *
 *  Comments: InspectComment / PickupComment - the player character says something the first time the
 *  item is looked at (If Silent: never over a story monologue) / taken (queued after it).
 *
 *  Saving (SaveKit): every UPROPERTY(SaveGame) is saved. An item lying in the world is
 *  saved by SaveKit with its level (transform included; runtime spawned items are
 *  respawned). An item held by an inventory is excluded from that pass - the
 *  inventory saves and recreates it itself, so it follows the player between maps.
 *  Either way OnItemStateRestored runs after the saved values were written back.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AItemBase : public AActor, public ISaveKitSaveable
{
	GENERATED_BODY()

	/** Visible mesh and root component for the item */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

protected:

	/** Descriptive data for this item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FItemData ItemData;

	/** Identifies this item type. Used for lookups, lock / quest matching, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FGameplayTag ItemTag;

	/** Stencil value written to the Custom Depth buffer while highlighted. Read by the outline post process material */
	UPROPERTY(EditAnywhere, Category="Item|Highlight", meta = (ClampMin = 0, ClampMax = 255))
	int32 HighlightStencilValue = 1;

	/** True while the item is currently highlighted */
	bool bIsHighlighted = false;

	/** True while an inventory holds the item. Set by UInventoryComponent */
	bool bInInventory = false;

	/** Played where the item hits something while simulating physics (dropped / thrown). Louder the harder it hits. Empty = silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Drop")
	TObjectPtr<USoundBase> ImpactSound;

	/** Slower hits than this are silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Drop", meta = (ClampMin = 0, Units = "cm/s"))
	float MinImpactSpeed = 100.0f;

	/** Hits at this speed and above play ImpactSound at full volume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Drop", meta = (ClampMin = 1, Units = "cm/s"))
	float FullImpactSpeed = 800.0f;

	/** Noise loudness (0..1, AI hearing) of a hit at FullImpactSpeed; slower hits are quieter (tag "Impact"). 0 = silent for AI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Drop", meta = (ClampMin = 0, ClampMax = 1))
	float ImpactNoiseLoudness = 0.8f;

	/** Said when the item is inspected (E). By default once per playthrough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Comments")
	FMonologueComment InspectComment;

	/** Said when the item is taken (picked up into the inventory). By default once per playthrough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Comments")
	FMonologueComment PickupComment;

	/** Played (2D) when the player takes the item. Empty = the default from Project Settings -> Horror Template */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Sound")
	TObjectPtr<USoundBase> PickupSound;

	/** The item's scale in the world, recorded when picked up and restored when dropped (hands use their own). Saved */
	UPROPERTY(SaveGame)
	FVector WorldScale = FVector::OneVector;

	/** Time of the last impact sound, so a bouncing item doesn't spam it */
	double LastImpactTime = -1.0;

public:

	/**
	 *  Constructor. Takes the object initializer so subclasses can override default
	 *  subobject classes (e.g. AFlashlightItem swapping in a spot light) and pass it
	 *  all the way down the hierarchy.
	 */
	AItemBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

public:

	/** Enables the Custom Depth outline for this item */
	UFUNCTION(BlueprintCallable, Category="Item")
	virtual void Highlight();

	/** Disables the Custom Depth outline for this item */
	UFUNCTION(BlueprintCallable, Category="Item")
	virtual void Unhighlight();

	/** Passes highlight state changes to Blueprint for extra feedback (sound, VFX) */
	UFUNCTION(BlueprintImplementableEvent, Category="Item", meta = (DisplayName = "OnHighlightChanged"))
	void BP_OnHighlightChanged(bool bHighlighted);

	/**
	 *  Called by the inventory whenever the item is put away out of sight: picked up
	 *  without going into a hand, or taken out of a hand. The actor itself is kept
	 *  (hidden), so all of its state survives. Override to stop running behaviour,
	 *  e.g. ALightItem switches itself off.
	 */
	virtual void OnStashed();

	/** Passes stashing to Blueprint */
	UFUNCTION(BlueprintImplementableEvent, Category="Item", meta = (DisplayName = "OnStashed"))
	void BP_OnStashed();

	/** Whether the player can hold this item up in front of the camera and inspect it */
	UFUNCTION(BlueprintPure, Category="Item")
	virtual bool CanBeInspected() const { return true; }

	/** Whether the player can pick this item up into the inventory */
	UFUNCTION(BlueprintPure, Category="Item")
	virtual bool CanBePickedUp() const { return false; }

	/** Whether this item can be equipped into a hand slot */
	UFUNCTION(BlueprintPure, Category="Item")
	virtual bool CanBeEquipped() const { return false; }

	/** Returns the item's descriptive data */
	UFUNCTION(BlueprintPure, Category="Item")
	const FItemData& GetItemData() const { return ItemData; }

	/** Returns the item's identifying gameplay tag */
	UFUNCTION(BlueprintPure, Category="Item")
	FGameplayTag GetItemTag() const { return ItemTag; }

	/** Returns the item's localized display name */
	UFUNCTION(BlueprintPure, Category="Item")
	FText GetDisplayName() const { return ItemData.DisplayName; }

	/** Returns whether this item occupies both hands */
	UFUNCTION(BlueprintPure, Category="Item")
	bool RequiresBothHands() const { return ItemData.bRequiresBothHands; }

	/** Returns which hand this item is equipped in */
	UFUNCTION(BlueprintPure, Category="Item")
	EItemEquipHand GetEquipHand() const { return ItemData.EquipHand; }

	/** Returns whether the item is currently highlighted */
	UFUNCTION(BlueprintPure, Category="Item")
	bool IsHighlighted() const { return bIsHighlighted; }

	const FMonologueComment& GetInspectComment() const { return InspectComment; }
	const FMonologueComment& GetPickupComment() const { return PickupComment; }

	/** The player took the item: PickupSound (or the default one), 2D */
	void PlayPickupSound();

	/** Returns the mesh component */
	UFUNCTION(BlueprintPure, Category="Item")
	UStaticMeshComponent* GetMesh() const { return Mesh; }

	/** Returns whether an inventory currently holds this item */
	UFUNCTION(BlueprintPure, Category="Item")
	bool IsInInventory() const { return bInInventory; }

	/** Called by the inventory when it takes or releases the item */
	void SetInInventory(bool bNewInInventory) { bInInventory = bNewInInventory; }

	/** World scale to restore when the item is dropped */
	FVector GetWorldScale() const { return WorldScale; }
	void SetWorldScale(const FVector& NewScale) { WorldScale = NewScale; }

	/** Called by the inventory after the item was dropped / thrown into the world. Override and call Super */
	virtual void OnDropped(bool bThrown);

	/** The item left the player's hand into the world. bThrown = thrown, not just dropped */
	UFUNCTION(BlueprintImplementableEvent, Category="Item|Drop", meta = (DisplayName = "Item Dropped"))
	void BP_OnDropped(bool bThrown);

	/** The item hit something hard enough to be heard (Speed in cm/s). Phase 5 noise for the AI hooks in here */
	UFUNCTION(BlueprintImplementableEvent, Category="Item|Drop", meta = (DisplayName = "Item Impact"))
	void BP_OnImpact(float Speed, FVector Location);

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;
	virtual void OnSaveDataLoaded_Implementation() override;

	/**
	 *  Called after the saved UPROPERTY(SaveGame) values were written back into the item,
	 *  both for an item in the world and for one recreated by the inventory. The members
	 *  hold the saved values, but nothing was re-applied yet: override to rebuild visuals
	 *  and timers from them (e.g. ALightItem switches the light back on). Call Super
	 */
	virtual void OnItemStateRestored();

	/** Passes the restore to Blueprint. Mark Blueprint variables as SaveGame to have them saved */
	UFUNCTION(BlueprintImplementableEvent, Category="Item|Save", meta = (DisplayName = "Item State Restored"))
	void BP_OnItemStateRestored();

private:

	/** Physics hit of the mesh: impact sound + Item Impact */
	UFUNCTION()
	void HandleMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
};

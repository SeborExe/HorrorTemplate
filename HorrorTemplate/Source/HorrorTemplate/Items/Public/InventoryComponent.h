// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ItemTypes.h"
#include "SaveKitSaveable.h"
#include "Serialization/CustomVersion.h"
#include "UObject/ObjectVersion.h"
#include "InventoryComponent.generated.h"

class AItemBase;
class APawn;
class USkeletalMeshComponent;

/** Broadcast when the owned item list changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryChangedDelegate);

/** Broadcast when a hand slot is equipped or cleared. Item is null when cleared */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FEquippedChangedDelegate, EItemEquipHand, Hand, AItemBase*, Item);

/** Broadcast when the player starts inspecting a world item */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInspectionStartedDelegate, AItemBase*, Item);

/** Broadcast when the player stops inspecting a world item (picked up or put back) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInspectionEndedDelegate);

/**
 *  Inventory for a first person character, meant to live on the Player Controller
 *  so it survives pawn death / respawn.
 *
 *  Holds the actual item actors, not just their classes, so per-item state (e.g. a
 *  flashlight's battery) is never lost. Items not in a hand are stashed: hidden, no
 *  collision, no physics, detached. Equipped items are shown and attached to the
 *  pawn's first person mesh at the hand_r / hand_l sockets (or the item's own socket).
 *  A two handed item (FItemData::bRequiresBothHands) is one actor occupying both slots.
 *  The inventory destroys every item it holds when it ends play.
 *
 *  Every held item is a runtime actor in the persistent level: picking up an item placed
 *  in a level replaces it with a copy, so SaveKit records the placed one as destroyed.
 *  Saving (SaveKit, through its owner's record): the inventory writes each held item's
 *  class, hand slot and UPROPERTY(SaveGame) values itself, and on load spawns the items
 *  again and puts them back in the same hands. It doesn't depend on the level's state,
 *  so the items follow the player between maps.
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UInventoryComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	/** Constructor */
	UInventoryComponent();

	/** Broadcast when the owned item list changes */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FInventoryChangedDelegate OnInventoryChanged;

	/** Broadcast when a hand slot is equipped or cleared */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FEquippedChangedDelegate OnEquippedChanged;

	/** Broadcast when item inspection starts. Forwarded from the interaction component */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FInspectionStartedDelegate OnInspectionStarted;

	/** Broadcast when item inspection ends. Forwarded from the interaction component */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FInspectionEndedDelegate OnInspectionEnded;

protected:

	/** Every item the owner holds, equipped or stashed. Duplicates of a class are separate actors */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	TArray<TObjectPtr<AItemBase>> Items;

	/** Item held in the right hand, if any. A two handed item is held in both slots */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	TObjectPtr<AItemBase> EquippedRightItem;

	/** Item held in the left hand, if any. A two handed item is held in both slots */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	TObjectPtr<AItemBase> EquippedLeftItem;

	/** True while a two handed item occupies both hand slots */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	bool bTwoHandedEquipped = false;

	/** Socket / bone on the first person mesh the right hand item attaches to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Inventory")
	FName RightHandSocketName = FName("hand_r");

	/** Socket / bone on the first person mesh the left hand item attaches to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Inventory")
	FName LeftHandSocketName = FName("hand_l");

public:

	/** Spawns a new item of the given class with its default state and stashes it. Returns the new item, or null */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	AItemBase* AddItem(TSubclassOf<AItemBase> ItemClass);

	/**
	 *  Takes an existing item actor (e.g. one picked up from the world) into the
	 *  inventory, keeping its state, and stashes it. An item placed in a streamed level
	 *  or World Partition cell is re-spawned in the persistent level (copying its
	 *  property values) so it isn't destroyed when that level unloads.
	 *  Returns the actor that is now held - use it instead of Item - or null on failure.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	AItemBase* AddItemActor(AItemBase* Item);

	/** Removes and destroys one item of the given class. Prefers a stashed copy over an equipped one */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool RemoveItem(TSubclassOf<AItemBase> ItemClass);

	/** Removes and destroys a specific held item, unequipping it first if needed */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool RemoveItemActor(AItemBase* Item);

	/**
	 *  Takes a held item out of the inventory and puts it into the world at Location / Rotation with physics
	 *  and Velocity (cm/s). It keeps its state (a lit flashlight stays lit) and can be picked up again.
	 *  Needs a mesh with simple collision, or it can't simulate. bThrown is passed to the item's Item Dropped
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool DropItemActor(AItemBase* Item, FVector Location, FRotator Rotation, FVector Velocity, bool bThrown = false);

	/** Returns true if the inventory holds at least one item of the class */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool HasItem(TSubclassOf<AItemBase> ItemClass) const;

	/** Returns true if the inventory holds an item whose ItemTag exactly matches Tag */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool HasItemWithTag(FGameplayTag Tag) const;

	/** Returns a held item whose ItemTag exactly matches Tag (stashed copies first), or null */
	UFUNCTION(BlueprintPure, Category="Inventory")
	AItemBase* FindItemWithTag(FGameplayTag Tag) const;

	/**
	 *  Equips an owned item of the class into a hand. Uses a stashed copy if there is
	 *  one, otherwise moves the equipped copy. A two handed item ignores Hand and takes
	 *  both slots. Hand == Any picks a free hand, honoring the item's own EquipHand.
	 *  Whatever is in the target hand(s) is stashed first.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool EquipToHand(TSubclassOf<AItemBase> ItemClass, EItemEquipHand Hand);

	/** Same as EquipToHand, for a specific held item */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool EquipItemActor(AItemBase* Item, EItemEquipHand Hand);

	/**
	 *  Equips a stashed item of the class into its natural hand when that hand is free
	 *  (both hands for a two handed item). Never displaces an equipped item.
	 *  Returns true if it got equipped.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool AutoEquip(TSubclassOf<AItemBase> ItemClass);

	/** Same as AutoEquip, for a specific held item */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool AutoEquipItemActor(AItemBase* Item);

	/**
	 *  Activates UseItem on the item equipped in the given hand (Left or Right).
	 *  A two handed item is activated only by Left, matching the mouse button convention.
	 */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void UseHandItem(EItemEquipHand Hand);

	/** Stashes the item in a hand. Clears both slots for a two handed item. Any = both hands */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void UnequipHand(EItemEquipHand Hand);

	/** Stashes the items in both hands */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	void UnequipAll();

	/** Moves the equipped items onto NewPawn (or hides them if null). Call from the controller on possess / unpossess */
	void HandlePawnChanged(APawn* NewPawn);

	/** Fires OnInspectionStarted. Called by the interaction component when the player begins inspecting Item */
	void NotifyInspectionStarted(AItemBase* Item);

	/** Fires OnInspectionEnded. Called by the interaction component when the player stops inspecting */
	void NotifyInspectionEnded();

	/** Returns the class of every held item (one entry per item) */
	UFUNCTION(BlueprintPure, Category="Inventory")
	TArray<TSubclassOf<AItemBase>> GetOwnedItems() const;

	/** Returns every held item actor */
	UFUNCTION(BlueprintPure, Category="Inventory")
	TArray<AItemBase*> GetItems() const;

	/** Returns the item held in the given hand, or null. Any = right, then left */
	UFUNCTION(BlueprintPure, Category="Inventory")
	AItemBase* GetEquippedItem(EItemEquipHand Hand) const;

	/** Returns true if the given hand is occupied (Any = either hand) */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsHandOccupied(EItemEquipHand Hand) const;

	/** Returns true if the item is currently in a hand */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsItemEquipped(const AItemBase* Item) const;

	/** Returns true if a two handed item occupies both hands */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsTwoHandedEquipped() const { return bTwoHandedEquipped; }

	// ISaveKitSaveable
	virtual void SerializeCustomData(FArchive& Ar, int32 DataVersion) override;
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** One held item as read from a save, waiting to be spawned in OnSaveDataLoaded */
	struct FSavedItem
	{
		FString ClassPath;
		uint8 Slot = 0;
		TArray<uint8> Properties;
		TArray<uint8> Custom;
	};

	/** Items read by SerializeCustomData. Spawning waits for OnSaveDataLoaded, outside the deserialization */
	TArray<FSavedItem> PendingSavedItems;

	/** True when SerializeCustomData read a save, so OnSaveDataLoaded knows to rebuild the items */
	bool bHasPendingSave = false;

	/** Destroys every held item and empties the hands, without broadcasting per item */
	void ClearAllItems();

	/** Spawns a saved item, adds it, puts it in its hand and writes its saved values back */
	void RestoreSavedItem(const FSavedItem& Saved, int32 DataVersion);

	/** Destroys every held item */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Returns the pawn the items belong to: the owning controller's pawn, or the owner itself if it's a pawn */
	APawn* GetOwningPawn() const;

	/** Resolves the possessed pawn's first person mesh */
	USkeletalMeshComponent* GetAttachMesh() const;

	/** Returns the first held item of exactly this class, preferring a stashed one. With bStashedOnly, equipped items are skipped */
	AItemBase* FindItemOfClass(TSubclassOf<AItemBase> ItemClass, bool bStashedOnly = false) const;

	/**
	 *  Re-spawns Item in the persistent level with Item as the property template, destroys the original
	 *  and returns the copy. Used for every item placed in a level (and anything outside the persistent
	 *  level), so the inventory only ever holds runtime actors
	 */
	AItemBase* MoveToPersistentLevel(AItemBase* Item);

	/** Data version passed to the held items' SerializeCustomData when the save is applied */
	int32 PendingDataVersion = 0;

	/** Engine / custom versions the save was written with, applied to each item's data when it's read back */
	FPackageFileVersion PendingUEVersion;
	int32 PendingLicenseeUEVersion = 0;
	FCustomVersionContainer PendingCustomVersions;

	/** Calls OnEquipped on an equippable item and broadcasts OnEquippedChanged. Hand == Any means a two handed item (both slots) */
	void FinishEquip(AItemBase* Item, EItemEquipHand Hand);

	/** Re-attaches the item recorded in a single hand slot (Right or Left) to the current pawn, clearing the slot if that fails */
	void ReattachHand(EItemEquipHand Hand);

	/** Returns the socket to attach Item to: the item's own equip socket, else the hand socket */
	FName ResolveAttachSocket(const AItemBase* Item, EItemEquipHand Hand) const;

	/** Hides the item, disables its collision and physics, detaches it and calls OnStashed */
	void StashItem(AItemBase* Item);

	/** Shows the item and attaches it to the given socket on the pawn's first person mesh */
	bool AttachToHand(AItemBase* Item, FName SocketName);

	/** Stashes the item in a single hand slot (Right or Left only) and clears the slot */
	void ClearHand(EItemEquipHand Hand);
};

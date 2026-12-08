// Copyright Epic Games, Inc. All Rights Reserved.


#include "InventoryComponent.h"
#include "ItemBase.h"
#include "ItemEquippable.h"
#include "HorrorTemplateCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "UObject/SoftObjectPath.h"
#include "HorrorTemplate.h"

namespace InventorySavePrivate
{
	/** Bump when the layout written by UInventoryComponent::SerializeCustomData changes */
	static constexpr int32 FormatVersion = 1;

	/** Where a held item was when the game was saved */
	enum ESavedSlot : uint8
	{
		Stashed = 0,
		RightHand = 1,
		LeftHand = 2,
		BothHands = 3
	};

	/** Placed in a level by the editor rather than spawned at runtime - the same test SaveKit uses */
	static bool IsPlacedActor(const AActor* Actor)
	{
		return Actor->IsNetStartupActor() || Actor->HasAnyFlags(RF_WasLoaded);
	}

	/** Writes the item's UPROPERTY(SaveGame) values and custom data the same way SaveKit does for world actors */
	static void WriteItem(AItemBase* Item, int32 DataVersion, TArray<uint8>& OutProperties, TArray<uint8>& OutCustom)
	{
		{
			FMemoryWriter Writer(OutProperties, /*bIsPersistent*/ true);
			FObjectAndNameAsStringProxyArchive ProxyAr(Writer, /*bLoadIfFindFails*/ false);
			ProxyAr.ArIsSaveGame = true;
			// write values equal to the defaults too: the item comes back from its class, not from the actor it was copied from
			ProxyAr.ArNoDelta = true;
			Item->SerializeScriptProperties(ProxyAr);
		}

		{
			FMemoryWriter Writer(OutCustom, true);
			FObjectAndNameAsStringProxyArchive ProxyAr(Writer, false);
			ProxyAr.ArIsSaveGame = true;
			Item->SerializeCustomData(ProxyAr, DataVersion);
		}
	}
}

UInventoryComponent::UInventoryComponent()
{
	// purely event driven
	PrimaryComponentTick.bCanEverTick = false;
}

void UInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// the inventory owns its items; don't leave hidden actors behind
	for (AItemBase* Item : Items)
	{
		if (IsValid(Item))
		{
			Item->Destroy();
		}
	}

	Items.Empty();
	PendingSavedItems.Empty();
	bHasPendingSave = false;
	EquippedRightItem = nullptr;
	EquippedLeftItem = nullptr;
	bTwoHandedEquipped = false;

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Adding / removing
// ---------------------------------------------------------------------------

AItemBase* UInventoryComponent::AddItem(TSubclassOf<AItemBase> ItemClass)
{
	UWorld* World = GetWorld();

	if (!ItemClass || !World)
	{
		return nullptr;
	}

	APawn* OwningPawn = GetOwningPawn();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwningPawn;
	SpawnParams.Instigator = OwningPawn;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FTransform SpawnTransform = OwningPawn ? OwningPawn->GetActorTransform() : FTransform::Identity;

	AItemBase* NewItem = World->SpawnActor<AItemBase>(ItemClass, SpawnTransform, SpawnParams);
	if (!NewItem)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("AddItem: failed to spawn '%s'"), *GetNameSafe(*ItemClass));
		return nullptr;
	}

	AItemBase* HeldItem = AddItemActor(NewItem);
	if (!HeldItem)
	{
		// not accepted (e.g. not pickup-able) - don't leave the spawned actor lying around
		NewItem->Destroy();
	}

	return HeldItem;
}

AItemBase* UInventoryComponent::AddItemActor(AItemBase* Item)
{
	UWorld* World = GetWorld();

	if (!IsValid(Item) || !World)
	{
		return nullptr;
	}

	if (Items.Contains(Item))
	{
		return Item;
	}

	if (!Item->CanBePickedUp())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("AddItemActor: '%s' cannot be picked up"), *GetNameSafe(Item));
		return nullptr;
	}

	// remembered for dropping it again (the hand applies its own scale)
	Item->SetWorldScale(Item->GetActorScale3D());

	// put it away first: this detaches it from the inspection camera and stops any running behaviour
	StashItem(Item);

	// held items are always runtime actors in the persistent level:
	//  - a streamed level / World Partition cell destroys its actors when it unloads
	//  - a placed item gets destroyed here, so SaveKit remembers it is gone from the level,
	//    while the inventory saves and recreates the copy itself
	if (Item->GetLevel() != World->PersistentLevel || InventorySavePrivate::IsPlacedActor(Item))
	{
		Item = MoveToPersistentLevel(Item);

		if (!Item)
		{
			return nullptr;
		}
	}

	Item->SetOwner(GetOwningPawn());
	Item->SetInInventory(true);
	Items.Add(Item);

	OnInventoryChanged.Broadcast();
	return Item;
}

AItemBase* UInventoryComponent::MoveToPersistentLevel(AItemBase* Item)
{
	UWorld* World = GetWorld();

	if (!Item || !World)
	{
		return nullptr;
	}

	// the template copies every UPROPERTY value, so state such as battery charge carries over
	FActorSpawnParameters SpawnParams;
	SpawnParams.Template = Item;
	SpawnParams.Owner = GetOwningPawn();
	SpawnParams.OverrideLevel = World->PersistentLevel;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AItemBase* Copy = World->SpawnActor<AItemBase>(Item->GetClass(), Item->GetActorTransform(), SpawnParams);
	if (!Copy)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("AddItemActor: failed to move '%s' into the persistent level"), *GetNameSafe(Item));
		return nullptr;
	}

	Item->Destroy();

	// make sure the copy is in the same stashed state as the original
	StashItem(Copy);

	return Copy;
}

bool UInventoryComponent::RemoveItem(TSubclassOf<AItemBase> ItemClass)
{
	return RemoveItemActor(FindItemOfClass(ItemClass));
}

bool UInventoryComponent::RemoveItemActor(AItemBase* Item)
{
	if (!Item || !Items.Contains(Item))
	{
		return false;
	}

	if (IsItemEquipped(Item))
	{
		// UnequipHand handles the two handed case (clears both slots)
		UnequipHand(EquippedRightItem == Item ? EItemEquipHand::Right : EItemEquipHand::Left);
	}

	Items.Remove(Item);
	Item->SetInInventory(false);
	Item->Destroy();

	OnInventoryChanged.Broadcast();
	return true;
}

bool UInventoryComponent::DropItemActor(AItemBase* Item, FVector Location, FRotator Rotation, FVector Velocity, bool bThrown)
{
	if (!IsValid(Item) || !Items.Contains(Item))
	{
		return false;
	}

	// out of the hand without stashing (stashing would hide it and switch a flashlight off)
	if (bTwoHandedEquipped && EquippedRightItem == Item)
	{
		EquippedRightItem = nullptr;
		EquippedLeftItem = nullptr;
		bTwoHandedEquipped = false;

		if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
		{
			Equippable->OnUnequipped();
		}

		OnEquippedChanged.Broadcast(EItemEquipHand::Right, nullptr);
		OnEquippedChanged.Broadcast(EItemEquipHand::Left, nullptr);
	}
	else if (EquippedRightItem == Item || EquippedLeftItem == Item)
	{
		const EItemEquipHand Hand = (EquippedRightItem == Item) ? EItemEquipHand::Right : EItemEquipHand::Left;
		(Hand == EItemEquipHand::Right ? EquippedRightItem : EquippedLeftItem) = nullptr;

		if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
		{
			Equippable->OnUnequipped();
		}

		OnEquippedChanged.Broadcast(Hand, nullptr);
	}

	Items.Remove(Item);
	Item->SetInInventory(false);
	Item->SetOwner(nullptr);

	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Item->SetActorScale3D(Item->GetWorldScale());
	Item->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	Item->SetActorHiddenInGame(false);
	Item->SetActorEnableCollision(true);

	if (UStaticMeshComponent* ItemMesh = Item->GetMesh())
	{
		ItemMesh->SetSimulatePhysics(true);

		if (ItemMesh->IsSimulatingPhysics())
		{
			ItemMesh->SetPhysicsLinearVelocity(Velocity);

			// a little tumble so it doesn't fly like a brick
			const float Spin = bThrown ? 360.0f : 90.0f;
			ItemMesh->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-Spin, Spin), FMath::FRandRange(-Spin, Spin), FMath::FRandRange(-Spin, Spin)));
		}
		else
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("DropItemActor: '%s' can't simulate physics (does its mesh have simple collision?) - it stays where it was dropped"), *GetNameSafe(Item));
		}
	}

	Item->OnDropped(bThrown);

	OnInventoryChanged.Broadcast();
	return true;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

bool UInventoryComponent::HasItem(TSubclassOf<AItemBase> ItemClass) const
{
	return FindItemOfClass(ItemClass) != nullptr;
}

bool UInventoryComponent::HasItemWithTag(FGameplayTag Tag) const
{
	return FindItemWithTag(Tag) != nullptr;
}

AItemBase* UInventoryComponent::FindItemWithTag(FGameplayTag Tag) const
{
	if (!Tag.IsValid())
	{
		return nullptr;
	}

	AItemBase* EquippedMatch = nullptr;

	for (AItemBase* Item : Items)
	{
		if (!IsValid(Item) || !Item->GetItemTag().MatchesTagExact(Tag))
		{
			continue;
		}

		if (!IsItemEquipped(Item))
		{
			return Item;
		}

		if (!EquippedMatch)
		{
			EquippedMatch = Item;
		}
	}

	return EquippedMatch;
}

AItemBase* UInventoryComponent::FindItemOfClass(TSubclassOf<AItemBase> ItemClass, bool bStashedOnly) const
{
	if (!ItemClass)
	{
		return nullptr;
	}

	AItemBase* EquippedMatch = nullptr;

	for (AItemBase* Item : Items)
	{
		if (!IsValid(Item) || Item->GetClass() != ItemClass)
		{
			continue;
		}

		if (!IsItemEquipped(Item))
		{
			return Item;
		}

		if (!EquippedMatch)
		{
			EquippedMatch = Item;
		}
	}

	return bStashedOnly ? nullptr : EquippedMatch;
}

TArray<TSubclassOf<AItemBase>> UInventoryComponent::GetOwnedItems() const
{
	TArray<TSubclassOf<AItemBase>> Classes;
	Classes.Reserve(Items.Num());

	for (const AItemBase* Item : Items)
	{
		if (IsValid(Item))
		{
			Classes.Add(Item->GetClass());
		}
	}

	return Classes;
}

TArray<AItemBase*> UInventoryComponent::GetItems() const
{
	TArray<AItemBase*> Result;
	Result.Reserve(Items.Num());

	for (AItemBase* Item : Items)
	{
		if (IsValid(Item))
		{
			Result.Add(Item);
		}
	}

	return Result;
}

AItemBase* UInventoryComponent::GetEquippedItem(EItemEquipHand Hand) const
{
	switch (Hand)
	{
	case EItemEquipHand::Right:
		return EquippedRightItem;

	case EItemEquipHand::Left:
		return EquippedLeftItem;

	default:
		return EquippedRightItem ? EquippedRightItem.Get() : EquippedLeftItem.Get();
	}
}

bool UInventoryComponent::IsHandOccupied(EItemEquipHand Hand) const
{
	switch (Hand)
	{
	case EItemEquipHand::Right:
		return EquippedRightItem != nullptr;

	case EItemEquipHand::Left:
		return EquippedLeftItem != nullptr;

	default:
		return EquippedRightItem != nullptr || EquippedLeftItem != nullptr;
	}
}

bool UInventoryComponent::IsItemEquipped(const AItemBase* Item) const
{
	return Item && (EquippedRightItem.Get() == Item || EquippedLeftItem.Get() == Item);
}

// ---------------------------------------------------------------------------
// Equipping
// ---------------------------------------------------------------------------

bool UInventoryComponent::EquipToHand(TSubclassOf<AItemBase> ItemClass, EItemEquipHand Hand)
{
	AItemBase* Item = FindItemOfClass(ItemClass);
	if (!Item)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("EquipToHand: no '%s' in the inventory"), *GetNameSafe(*ItemClass));
		return false;
	}

	return EquipItemActor(Item, Hand);
}

bool UInventoryComponent::EquipItemActor(AItemBase* Item, EItemEquipHand Hand)
{
	if (!IsValid(Item) || !Items.Contains(Item))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("EquipItemActor: item is null or not held"));
		return false;
	}

	if (!Item->CanBeEquipped())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("EquipItemActor: '%s' is not equippable"), *GetNameSafe(Item));
		return false;
	}

	// check up front so a missing pawn doesn't empty the player's hands for nothing
	if (!GetAttachMesh())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("EquipItemActor: no first person mesh to attach '%s' to"), *GetNameSafe(Item));
		return false;
	}

	// moving an item that's already in a hand: take it out of that hand first
	if (IsItemEquipped(Item))
	{
		UnequipHand(EquippedRightItem == Item ? EItemEquipHand::Right : EItemEquipHand::Left);
	}

	// two handed: ignore the requested hand, take both slots with the one actor
	if (Item->RequiresBothHands())
	{
		UnequipAll();

		if (!AttachToHand(Item, ResolveAttachSocket(Item, EItemEquipHand::Right)))
		{
			StashItem(Item);
			return false;
		}

		EquippedRightItem = Item;
		EquippedLeftItem = Item;
		bTwoHandedEquipped = true;

		FinishEquip(Item, EItemEquipHand::Any);
		return true;
	}

	// one handed: resolve which hand to use
	EItemEquipHand TargetHand = Hand;
	const EItemEquipHand AllowedHand = Item->GetEquipHand();

	if (AllowedHand == EItemEquipHand::Left || AllowedHand == EItemEquipHand::Right)
	{
		// the item restricts itself to a specific hand
		TargetHand = AllowedHand;
	}
	else if (TargetHand == EItemEquipHand::Any)
	{
		// nobody cares which hand: prefer the right, fall back to the left if only the right is taken
		TargetHand = (IsHandOccupied(EItemEquipHand::Right) && !IsHandOccupied(EItemEquipHand::Left))
			? EItemEquipHand::Left
			: EItemEquipHand::Right;
	}

	// free the target hand (also clears a two handed item spanning both slots)
	UnequipHand(TargetHand);

	if (!AttachToHand(Item, ResolveAttachSocket(Item, TargetHand)))
	{
		StashItem(Item);
		return false;
	}

	if (TargetHand == EItemEquipHand::Right)
	{
		EquippedRightItem = Item;
	}
	else
	{
		EquippedLeftItem = Item;
	}

	FinishEquip(Item, TargetHand);
	return true;
}

bool UInventoryComponent::AutoEquip(TSubclassOf<AItemBase> ItemClass)
{
	return AutoEquipItemActor(FindItemOfClass(ItemClass, true));
}

bool UInventoryComponent::AutoEquipItemActor(AItemBase* Item)
{
	if (!IsValid(Item) || !Items.Contains(Item) || IsItemEquipped(Item) || !Item->CanBeEquipped())
	{
		return false;
	}

	// two handed only auto equips when both hands are empty
	if (Item->RequiresBothHands())
	{
		return !IsHandOccupied(EItemEquipHand::Any) && EquipItemActor(Item, EItemEquipHand::Any);
	}

	// one handed: only auto equip if the hand it wants is free
	switch (Item->GetEquipHand())
	{
	case EItemEquipHand::Right:
		return !IsHandOccupied(EItemEquipHand::Right) && EquipItemActor(Item, EItemEquipHand::Right);

	case EItemEquipHand::Left:
		return !IsHandOccupied(EItemEquipHand::Left) && EquipItemActor(Item, EItemEquipHand::Left);

	default: // Any: prefer the right hand, then the left
		if (!IsHandOccupied(EItemEquipHand::Right))
		{
			return EquipItemActor(Item, EItemEquipHand::Right);
		}
		if (!IsHandOccupied(EItemEquipHand::Left))
		{
			return EquipItemActor(Item, EItemEquipHand::Left);
		}
		return false;
	}
}

void UInventoryComponent::UseHandItem(EItemEquipHand Hand)
{
	// a two handed item answers to Left (LMB) only
	if (bTwoHandedEquipped && Hand != EItemEquipHand::Left)
	{
		return;
	}

	AItemBase* Item = nullptr;

	if (Hand == EItemEquipHand::Left)
	{
		Item = EquippedLeftItem;
	}
	else if (Hand == EItemEquipHand::Right)
	{
		Item = EquippedRightItem;
	}

	if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
	{
		Equippable->UseItem();
	}
}

void UInventoryComponent::UnequipHand(EItemEquipHand Hand)
{
	// a two handed item spans both slots, so any unequip puts the whole thing away
	if (bTwoHandedEquipped)
	{
		AItemBase* Item = EquippedRightItem;

		EquippedRightItem = nullptr;
		EquippedLeftItem = nullptr;
		bTwoHandedEquipped = false;

		if (Item)
		{
			if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
			{
				Equippable->OnUnequipped();
			}

			StashItem(Item);
		}

		OnEquippedChanged.Broadcast(EItemEquipHand::Right, nullptr);
		OnEquippedChanged.Broadcast(EItemEquipHand::Left, nullptr);
		return;
	}

	if (Hand == EItemEquipHand::Right || Hand == EItemEquipHand::Any)
	{
		ClearHand(EItemEquipHand::Right);
	}

	if (Hand == EItemEquipHand::Left || Hand == EItemEquipHand::Any)
	{
		ClearHand(EItemEquipHand::Left);
	}
}

void UInventoryComponent::UnequipAll()
{
	UnequipHand(EItemEquipHand::Any);
}

void UInventoryComponent::ClearHand(EItemEquipHand Hand)
{
	// Right / Left only; the two handed case is handled in UnequipHand
	TObjectPtr<AItemBase>& Slot = (Hand == EItemEquipHand::Right) ? EquippedRightItem : EquippedLeftItem;

	AItemBase* Item = Slot;
	if (!Item)
	{
		return;
	}

	Slot = nullptr;

	if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
	{
		Equippable->OnUnequipped();
	}

	StashItem(Item);

	OnEquippedChanged.Broadcast(Hand, nullptr);
}

void UInventoryComponent::FinishEquip(AItemBase* Item, EItemEquipHand Hand)
{
	if (AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
	{
		Equippable->OnEquipped(Hand);
	}

	if (Hand == EItemEquipHand::Any)
	{
		OnEquippedChanged.Broadcast(EItemEquipHand::Right, Item);
		OnEquippedChanged.Broadcast(EItemEquipHand::Left, Item);
	}
	else
	{
		OnEquippedChanged.Broadcast(Hand, Item);
	}
}

// ---------------------------------------------------------------------------
// Pawn changes
// ---------------------------------------------------------------------------

void UInventoryComponent::HandlePawnChanged(APawn* NewPawn)
{
	for (AItemBase* Item : Items)
	{
		if (IsValid(Item))
		{
			Item->SetOwner(NewPawn);
		}
	}

	// put the held items away with the old pawn; the hand slots are kept
	if (EquippedRightItem)
	{
		StashItem(EquippedRightItem);
	}

	if (EquippedLeftItem && EquippedLeftItem != EquippedRightItem)
	{
		StashItem(EquippedLeftItem);
	}

	if (!NewPawn)
	{
		return;
	}

	// put them back in the new pawn's hands
	if (bTwoHandedEquipped)
	{
		AItemBase* Item = EquippedRightItem;

		if (IsValid(Item) && AttachToHand(Item, ResolveAttachSocket(Item, EItemEquipHand::Right)))
		{
			FinishEquip(Item, EItemEquipHand::Any);
		}
		else
		{
			EquippedRightItem = nullptr;
			EquippedLeftItem = nullptr;
			bTwoHandedEquipped = false;

			OnEquippedChanged.Broadcast(EItemEquipHand::Right, nullptr);
			OnEquippedChanged.Broadcast(EItemEquipHand::Left, nullptr);
		}

		return;
	}

	ReattachHand(EItemEquipHand::Right);
	ReattachHand(EItemEquipHand::Left);
}

void UInventoryComponent::ReattachHand(EItemEquipHand Hand)
{
	TObjectPtr<AItemBase>& Slot = (Hand == EItemEquipHand::Right) ? EquippedRightItem : EquippedLeftItem;

	AItemBase* Item = Slot;
	if (!Item)
	{
		return;
	}

	if (IsValid(Item) && AttachToHand(Item, ResolveAttachSocket(Item, Hand)))
	{
		FinishEquip(Item, Hand);
		return;
	}

	// the new pawn can't hold it - leave it stashed
	Slot = nullptr;
	OnEquippedChanged.Broadcast(Hand, nullptr);
}

void UInventoryComponent::NotifyInspectionStarted(AItemBase* Item)
{
	OnInspectionStarted.Broadcast(Item);
}

void UInventoryComponent::NotifyInspectionEnded()
{
	OnInspectionEnded.Broadcast();
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

APawn* UInventoryComponent::GetOwningPawn() const
{
	// the component lives on the controller; the items belong to the possessed pawn
	if (const AController* OwningController = Cast<AController>(GetOwner()))
	{
		return OwningController->GetPawn();
	}

	return Cast<APawn>(GetOwner());
}

USkeletalMeshComponent* UInventoryComponent::GetAttachMesh() const
{
	if (const AHorrorTemplateCharacter* Character = Cast<AHorrorTemplateCharacter>(GetOwningPawn()))
	{
		return Character->GetFirstPersonMesh();
	}

	return nullptr;
}

FName UInventoryComponent::ResolveAttachSocket(const AItemBase* Item, EItemEquipHand Hand) const
{
	// item defined socket wins, so designers control exactly how it sits in the hand
	if (const AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
	{
		if (!Equippable->GetSocketName().IsNone())
		{
			return Equippable->GetSocketName();
		}
	}

	return (Hand == EItemEquipHand::Left) ? LeftHandSocketName : RightHandSocketName;
}

void UInventoryComponent::StashItem(AItemBase* Item)
{
	if (!IsValid(Item))
	{
		return;
	}

	Item->Unhighlight();
	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	// a simulating mesh with collision off would fall out of the world while hidden
	if (UStaticMeshComponent* ItemMesh = Item->GetMesh())
	{
		ItemMesh->SetSimulatePhysics(false);
	}

	Item->SetActorEnableCollision(false);
	Item->SetActorHiddenInGame(true);

	Item->OnStashed();
}

bool UInventoryComponent::AttachToHand(AItemBase* Item, FName SocketName)
{
	USkeletalMeshComponent* AttachMesh = GetAttachMesh();

	if (!IsValid(Item) || !AttachMesh)
	{
		return false;
	}

	Item->SetOwner(AttachMesh->GetOwner());

	if (UStaticMeshComponent* ItemMesh = Item->GetMesh())
	{
		ItemMesh->SetSimulatePhysics(false);
	}

	// held items don't collide with the world
	Item->SetActorEnableCollision(false);

	const FAttachmentTransformRules AttachmentRule(EAttachmentRule::SnapToTarget, false);
	Item->AttachToComponent(AttachMesh, AttachmentRule, SocketName);

	// equippables define how big they sit in the hand
	if (const AItemEquippable* Equippable = Cast<AItemEquippable>(Item))
	{
		Item->SetActorRelativeScale3D(Equippable->GetHandScale());
	}

	Item->SetActorHiddenInGame(false);
	return true;
}

// ---------------------------------------------------------------------------
// Saving (SaveKit)
// ---------------------------------------------------------------------------

void UInventoryComponent::SerializeCustomData(FArchive& Ar, int32 DataVersion)
{
	using namespace InventorySavePrivate;

	int32 Format = FormatVersion;
	Ar << Format;

	if (Ar.IsSaving())
	{
		const TArray<AItemBase*> HeldItems = GetItems();

		int32 NumItems = HeldItems.Num();
		Ar << NumItems;

		for (AItemBase* Item : HeldItems)
		{
			FString ClassPath = Item->GetClass()->GetPathName();

			uint8 Slot = Stashed;
			if (bTwoHandedEquipped && EquippedRightItem == Item)
			{
				Slot = BothHands;
			}
			else if (EquippedRightItem == Item)
			{
				Slot = RightHand;
			}
			else if (EquippedLeftItem == Item)
			{
				Slot = LeftHand;
			}

			// same hook SaveKit gives an item lying in the world
			ISaveKitSaveable::Execute_OnPreSave(Item);

			TArray<uint8> Properties;
			TArray<uint8> Custom;
			WriteItem(Item, DataVersion, Properties, Custom);

			Ar << ClassPath;
			Ar << Slot;
			Ar << Properties;
			Ar << Custom;
		}

		return;
	}

	// loading: only parse here; the items are spawned in OnSaveDataLoaded, outside SaveKit's deserialization
	PendingSavedItems.Reset();
	bHasPendingSave = false;

	if (Format > FormatVersion)
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Inventory save format %d is newer than this build (%d) - items not loaded."), Format, FormatVersion);
		return;
	}

	int32 NumItems = 0;
	Ar << NumItems;

	if (Ar.IsError() || NumItems < 0 || NumItems > 1024)
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Inventory save data is damaged (%d items) - items not loaded."), NumItems);
		return;
	}

	PendingSavedItems.SetNum(NumItems);

	for (FSavedItem& Saved : PendingSavedItems)
	{
		Ar << Saved.ClassPath;
		Ar << Saved.Slot;
		Ar << Saved.Properties;
		Ar << Saved.Custom;
	}

	if (Ar.IsError())
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Inventory save data could not be read - items not loaded."));
		PendingSavedItems.Reset();
		return;
	}

	bHasPendingSave = true;
	PendingDataVersion = DataVersion;

	// SaveKit sets the versions the save was written with on Ar; the item data was written with the same ones
	PendingUEVersion = Ar.UEVer();
	PendingLicenseeUEVersion = Ar.LicenseeUEVer();
	PendingCustomVersions = Ar.GetCustomVersions();
}

void UInventoryComponent::OnSaveDataLoaded_Implementation()
{
	if (!bHasPendingSave)
	{
		return;
	}

	bHasPendingSave = false;
	const TArray<FSavedItem> SavedItems = MoveTemp(PendingSavedItems);
	PendingSavedItems.Reset();

	// the save replaces whatever the player carried in this world so far
	ClearAllItems();

	for (const FSavedItem& Saved : SavedItems)
	{
		RestoreSavedItem(Saved, PendingDataVersion);
	}
}

void UInventoryComponent::ClearAllItems()
{
	UnequipAll();

	const TArray<TObjectPtr<AItemBase>> OldItems = MoveTemp(Items);
	Items.Reset();

	for (AItemBase* Item : OldItems)
	{
		if (IsValid(Item))
		{
			Item->SetInInventory(false);
			Item->Destroy();
		}
	}

	if (OldItems.Num() > 0)
	{
		OnInventoryChanged.Broadcast();
	}
}

void UInventoryComponent::RestoreSavedItem(const FSavedItem& Saved, int32 DataVersion)
{
	using namespace InventorySavePrivate;

	UClass* ItemClass = FSoftClassPath(Saved.ClassPath).TryLoadClass<AItemBase>();
	if (!ItemClass)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Inventory load: item class '%s' not found - item skipped."), *Saved.ClassPath);
		return;
	}

	AItemBase* Item = AddItem(ItemClass);
	if (!Item)
	{
		return;
	}

	// hands first: stashing / equipping must not run on the restored values (stashing switches a light off)
	switch (Saved.Slot)
	{
	case RightHand:
		EquipItemActor(Item, EItemEquipHand::Right);
		break;

	case LeftHand:
		EquipItemActor(Item, EItemEquipHand::Left);
		break;

	case BothHands:
		EquipItemActor(Item, EItemEquipHand::Any);
		break;

	default:
		break;
	}

	if (Saved.Properties.Num() > 0)
	{
		FMemoryReader Reader(Saved.Properties, /*bIsPersistent*/ true);
		Reader.SetUEVer(PendingUEVersion);
		Reader.SetLicenseeUEVer(PendingLicenseeUEVersion);
		Reader.SetCustomVersions(PendingCustomVersions);

		// created after the versions are set - the proxy copies the reader's state
		FObjectAndNameAsStringProxyArchive ProxyAr(Reader, /*bLoadIfFindFails*/ true);
		ProxyAr.ArIsSaveGame = true;
		ProxyAr.ArNoDelta = true;
		Item->SerializeScriptProperties(ProxyAr);

		if (ProxyAr.IsError())
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Inventory load: saved values of '%s' could not be fully read."), *GetNameSafe(Item));
		}
	}

	if (Saved.Custom.Num() > 0)
	{
		FMemoryReader Reader(Saved.Custom, true);
		Reader.SetUEVer(PendingUEVersion);
		Reader.SetLicenseeUEVer(PendingLicenseeUEVersion);
		Reader.SetCustomVersions(PendingCustomVersions);

		FObjectAndNameAsStringProxyArchive ProxyAr(Reader, true);
		ProxyAr.ArIsSaveGame = true;
		Item->SerializeCustomData(ProxyAr, DataVersion);
	}

	// same hook SaveKit gives an item lying in the world: rebuild visuals from the restored values
	ISaveKitSaveable::Execute_OnSaveDataLoaded(Item);
}

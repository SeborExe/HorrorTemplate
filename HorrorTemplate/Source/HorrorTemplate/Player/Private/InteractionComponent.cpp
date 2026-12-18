// Copyright Epic Games, Inc. All Rights Reserved.


#include "InteractionComponent.h"
#include "InteractiveObject.h"
#include "HorrorNPC.h"
#include "ItemBase.h"
#include "NoteItem.h"
#include "InventoryComponent.h"
#include "InteractableInterface.h"
#include "HorrorMainPlayerController.h"
#include "HorrorTemplateCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "HorrorTemplate.h"
#include "HorrorGameplayTags.h"
#include "QuestFunctionLibrary.h"
#include "MonologueComponent.h"

UInteractionComponent::UInteractionComponent()
{
	// focus runs on a timer; the tick only runs while an inspected item flies to the camera or back
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const AHorrorTemplateCharacter* Character = Cast<AHorrorTemplateCharacter>(GetOwner()))
	{
		CachedCamera = Character->GetFirstPersonCameraComponent();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(FocusTimer, this, &UInteractionComponent::UpdateFocus, FocusCheckInterval, true);
	}
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FocusTimer);
	}

	// don't leave an item attached to a pawn that's going away
	if (bIsInspecting)
	{
		StopReading();
		CancelInspect();
	}
	else
	{
		SetFocusedItem(nullptr);
	}

	// no flight back now: the item lands in its place at once
	FinishReturn();

	SetFocusedInteractable(nullptr);

	Super::EndPlay(EndPlayReason);
}

void UInteractionComponent::Interact()
{
	if (IsInteractionBlocked())
	{
		return;
	}

	if (!bIsInspecting)
	{
		if (FocusedItem)
		{
			BeginInspect();
		}
		else if (AActor* Interactable = FocusedInteractable.Get(); IsValid(Interactable))
		{
			AInteractiveObject* HoldObject = Cast<AInteractiveObject>(Interactable);
			if (HoldObject && HoldObject->SupportsHoldInteraction())
			{
				// tap or hold is decided by the object when the key comes back up (StopInteract)
				EndHold(true);
				HeldObject = HoldObject;
				HoldObject->BeginHoldInteract(ResolveInteractingController());
			}
			else
			{
				// Execute_ dispatches to both C++ and Blueprint implementations
				IInteractableInterface::Execute_OnInteract(Interactable, ResolveInteractingController());
			}

			// the interaction may have changed the prompt (e.g. unlocked) - let listeners refresh
			if (FocusedInteractable == Interactable)
			{
				OnFocusedInteractableChanged.Broadcast(Interactable);
			}
		}

		return;
	}

	// notes: Interact toggles reading
	if (bIsReading)
	{
		StopReading();
		return;
	}

	if (Cast<ANoteItem>(InspectedItem))
	{
		StartReading();
		return;
	}

	// while inspecting, Interact picks the item up - but only if it can be picked up.
	// View-only items are left in inspection; the player exits with Cancel.
	if (InspectedItem && InspectedItem->CanBePickedUp())
	{
		ConfirmPickup();
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("InteractionComponent: '%s' cannot be picked up; use Cancel to stop inspecting"), *GetNameSafe(InspectedItem));
	}
}

void UInteractionComponent::StopInteract()
{
	EndHold(false);
}

void UInteractionComponent::EndHold(bool bCancelled)
{
	AInteractiveObject* Held = HeldObject.Get();
	HeldObject.Reset();

	if (!Held)
	{
		return;
	}

	Held->EndHoldInteract(ResolveInteractingController(), bCancelled);

	// the release may have opened / closed it - let the prompt refresh
	if (FocusedInteractable == Held)
	{
		OnFocusedInteractableChanged.Broadcast(Held);
	}
}

void UInteractionComponent::SetInteractionBlocked(bool bBlocked)
{
	InteractionBlockCount = FMath::Max(InteractionBlockCount + (bBlocked ? 1 : -1), 0);

	if (IsInteractionBlocked())
	{
		EndHold(true);
		SetFocusedItem(nullptr);
		SetFocusedInteractable(nullptr);
	}
}

void UInteractionComponent::UpdateFocus()
{
	if (bIsInspecting)
	{
		return;
	}

	// blocked: nothing is focused, so no outline and no prompt
	if (IsInteractionBlocked())
	{
		SetFocusedItem(nullptr);
		SetFocusedInteractable(nullptr);
		return;
	}

	UCameraComponent* Camera = ResolveCamera();
	UWorld* World = GetWorld();

	if (!Camera || !World)
	{
		return;
	}

	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * TraceDistance;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(GetOwner());

	FHitResult Hit;
	World->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, QueryParams);

	AActor* HitActor = Hit.GetActor();

	AItemBase* HitItem = Cast<AItemBase>(HitActor);

	// only items the player can actually interact with get focused / highlighted
	if (HitItem && !HitItem->CanBeInspected())
	{
		HitItem = nullptr;
	}

	SetFocusedItem(HitItem);

	// generic world interactables (doors, levers, ...) share the same trace and Interact key,
	// but only take over when the trace isn't already focused on an item.
	// Implements<> also finds Blueprint implementations, unlike a Cast to the I-class.
	bool bHitInteractable = !HitItem && HitActor && HitActor->Implements<UInteractableInterface>();

	// an interactive object with nothing to do right now (e.g. a powered fuse box) isn't focused
	if (bHitInteractable)
	{
		if (const AInteractiveObject* HitObject = Cast<AInteractiveObject>(HitActor))
		{
			bHitInteractable = HitObject->IsInteractionAvailable();
		}
		else if (const AHorrorNPC* HitNPC = Cast<AHorrorNPC>(HitActor))
		{
			// an NPC that can't talk now (talk disabled, hidden) is just a person standing there
			bHitInteractable = HitNPC->CanTalkNow();
		}
	}

	SetFocusedInteractable(bHitInteractable ? HitActor : nullptr);
}

void UInteractionComponent::SetFocusedInteractable(AActor* NewInteractable)
{
	if (FocusedInteractable == NewInteractable)
	{
		return;
	}

	// the previous one may have been destroyed while focused
	if (IsValid(FocusedInteractable.Get()))
	{
		IInteractableInterface::Execute_SetInteractionHighlight(FocusedInteractable.Get(), false);
	}

	FocusedInteractable = NewInteractable;

	if (FocusedInteractable)
	{
		IInteractableInterface::Execute_SetInteractionHighlight(FocusedInteractable.Get(), true);
	}

	OnFocusedInteractableChanged.Broadcast(FocusedInteractable);
}

void UInteractionComponent::SetFocusedItem(AItemBase* NewItem)
{
	if (FocusedItem == NewItem)
	{
		return;
	}

	if (FocusedItem)
	{
		FocusedItem->Unhighlight();
	}

	FocusedItem = NewItem;

	if (FocusedItem)
	{
		FocusedItem->Highlight();
	}

	OnFocusedItemChanged.Broadcast(FocusedItem);
}

void UInteractionComponent::BeginInspect()
{
	UCameraComponent* Camera = ResolveCamera();

	if (bIsInspecting || !FocusedItem || !Camera)
	{
		return;
	}

	// the item put down a moment ago lands at once
	FinishReturn();

	AItemBase* Item = FocusedItem;

	// stop focusing / highlighting the item while it's being inspected
	SetFocusedItem(nullptr);

	// remember how to put it back
	InspectRestoreTransform = Item->GetActorTransform();
	bInspectRestoreCollision = Item->GetActorEnableCollision();

	UStaticMeshComponent* ItemMesh = Item->GetMesh();
	bInspectRestoreSimulatePhysics = ItemMesh && ItemMesh->IsSimulatingPhysics();

	// a simulating body would ignore the attachment and drop away from the camera
	if (bInspectRestoreSimulatePhysics)
	{
		ItemMesh->SetSimulatePhysics(false);
	}

	Item->SetActorEnableCollision(false);

	// attach where it lies (keeping its world scale), then fly it to InspectDistance in front of the camera
	const FAttachmentTransformRules AttachRules(EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false);
	Item->AttachToComponent(Camera, AttachRules);

	if (InspectBlendTime > 0.0f)
	{
		InspectFlightStart = Item->GetRootComponent()->GetRelativeTransform();
		InspectFlightAlpha = 0.0f;
		SetComponentTickEnabled(true);
	}
	else
	{
		InspectFlightAlpha = 1.0f;
		Item->SetActorRelativeLocation(FVector(InspectDistance, 0.0f, 0.0f));
		Item->SetActorRelativeRotation(FRotator::ZeroRotator);
	}

	InspectedItem = Item;
	bIsInspecting = true;
	bInspectDragging = false;

	OnInspectStateChanged.Broadcast(true);

	if (UInventoryComponent* Inventory = GetInventory())
	{
		Inventory->NotifyInspectionStarted(Item);
	}

	// "a photo... of us?" - the character's comment, never over a story monologue
	if (Item->GetInspectComment().IsSet())
	{
		UHorrorMonologueLibrary::PlayComment(this, Item->GetInspectComment(), EMonologuePlayMode::IfSilent);
	}

	// a note may skip straight to reading
	if (const ANoteItem* Note = Cast<ANoteItem>(Item); Note && Note->ShouldReadOnInspect())
	{
		StartReading();
	}
}

ANoteItem* UInteractionComponent::GetReadNote() const
{
	return bIsReading ? Cast<ANoteItem>(InspectedItem) : nullptr;
}

void UInteractionComponent::StartReading()
{
	ANoteItem* Note = bIsInspecting ? Cast<ANoteItem>(InspectedItem) : nullptr;
	if (bIsReading || !Note)
	{
		return;
	}

	bIsReading = true;
	ReadPage = 0;

	// LMB turns pages now; a drag held into reading must not carry on afterwards
	bInspectDragging = false;

	Note->NotifyRead(ResolveInteractingController());
	OnReadingChanged.Broadcast(true, Note, ReadPage);
}

void UInteractionComponent::StopReading()
{
	if (!bIsReading)
	{
		return;
	}

	bIsReading = false;
	ReadPage = 0;
	OnReadingChanged.Broadcast(false, nullptr, 0);
}

void UInteractionComponent::TurnPage(int32 Direction)
{
	ANoteItem* Note = GetReadNote();
	if (!Note || Direction == 0)
	{
		return;
	}

	const int32 NewPage = FMath::Clamp(ReadPage + FMath::Sign(Direction), 0, Note->GetPageCount() - 1);
	if (NewPage != ReadPage)
	{
		ReadPage = NewPage;
		OnReadingChanged.Broadcast(true, Note, ReadPage);
	}
}

void UInteractionComponent::ConfirmPickup()
{
	if (!bIsInspecting || !InspectedItem)
	{
		return;
	}

	StopReading();

	AItemBase* Item = InspectedItem;

	InspectedItem = nullptr;
	bIsInspecting = false;
	bInspectDragging = false;

	UInventoryComponent* Inventory = GetInventory();

	// the inventory takes the actor itself, so its state (e.g. battery charge) is kept.
	// It may hand back a different actor if the item had to move to the persistent level.
	AItemBase* HeldItem = Inventory ? Inventory->AddItemActor(Item) : nullptr;

	if (HeldItem)
	{
		HeldItem->PlayPickupSound();

		// equippable items drop straight into a free matching hand
		Inventory->AutoEquipItemActor(HeldItem);

		// let quests react ("pick up the key"); the item's tag says which item it was
		FQuestEvent PickupEvent(HorrorTags::Event_Item_PickedUp);
		if (HeldItem->GetItemTag().IsValid())
		{
			PickupEvent.ContextTags.AddTag(HeldItem->GetItemTag());
		}
		PickupEvent.Instigator = GetOwner();
		UQuestFunctionLibrary::ReportEvent(this, PickupEvent);

		if (HeldItem->GetPickupComment().IsSet())
		{
			// queued: taking an item usually follows looking at it, and its comment may still be running
			UHorrorMonologueLibrary::PlayComment(this, HeldItem->GetPickupComment(), EMonologuePlayMode::Queue);
		}
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("InteractionComponent: '%s' could not be stored (no inventory?), putting it back"), *GetNameSafe(Item));
		RestoreInspectedItem(Item);
	}

	OnInspectStateChanged.Broadcast(false);

	if (Inventory)
	{
		Inventory->NotifyInspectionEnded();
	}
}

void UInteractionComponent::RestoreInspectedItem(AItemBase* Item)
{
	if (!IsValid(Item))
	{
		return;
	}

	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Item->SetActorTransform(InspectRestoreTransform);
	Item->SetActorEnableCollision(bInspectRestoreCollision);

	if (bInspectRestoreSimulatePhysics)
	{
		if (UStaticMeshComponent* ItemMesh = Item->GetMesh())
		{
			ItemMesh->SetSimulatePhysics(true);
		}
	}
}

void UInteractionComponent::CancelInspect()
{
	if (!bIsInspecting || !InspectedItem)
	{
		return;
	}

	// reading: Cancel only closes the text, the note stays in front of the camera
	if (bIsReading)
	{
		StopReading();
		return;
	}

	AItemBase* Item = InspectedItem;

	InspectedItem = nullptr;
	bIsInspecting = false;
	bInspectDragging = false;
	InspectFlightAlpha = 1.0f;

	if (InspectBlendTime > 0.0f && IsValid(Item))
	{
		StartReturn(Item);
	}
	else
	{
		RestoreInspectedItem(Item);
	}

	OnInspectStateChanged.Broadcast(false);

	if (UInventoryComponent* Inventory = GetInventory())
	{
		Inventory->NotifyInspectionEnded();
	}
}

void UInteractionComponent::AddInspectRotation(float Yaw, float Pitch)
{
	UCameraComponent* Camera = ResolveCamera();

	// no turning while it still flies up to the camera (the flight sets its rotation)
	if (!bIsInspecting || !InspectedItem || !Camera || bIsReading || InspectFlightAlpha < 1.0f)
	{
		return;
	}

	// like most games: hold LMB and move the mouse to turn it
	if (bRequireDragToRotate && !bInspectDragging)
	{
		return;
	}

	// rotate about the camera axes so dragging feels the same whatever way the item faces
	const FVector UpAxis = Camera->GetUpVector();
	const FVector RightAxis = Camera->GetRightVector();

	InspectedItem->AddActorWorldRotation(FQuat(UpAxis, FMath::DegreesToRadians(-Yaw * InspectRotationSpeed)));
	InspectedItem->AddActorWorldRotation(FQuat(RightAxis, FMath::DegreesToRadians(Pitch * InspectRotationSpeed)));
}

void UInteractionComponent::SetInspectDragging(bool bDragging)
{
	bInspectDragging = bDragging && bIsInspecting && !bIsReading;
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float BlendTime = FMath::Max(InspectBlendTime, 0.01f);

	// up to the camera: relative to it, so turning the view doesn't disturb the flight
	if (InspectFlightAlpha < 1.0f)
	{
		if (bIsInspecting && IsValid(InspectedItem))
		{
			InspectFlightAlpha = FMath::Min(InspectFlightAlpha + DeltaTime / BlendTime, 1.0f);
			const float Ease = FMath::SmoothStep(0.0f, 1.0f, InspectFlightAlpha);

			const FVector Location = FMath::Lerp(InspectFlightStart.GetLocation(), FVector(InspectDistance, 0.0f, 0.0f), static_cast<double>(Ease));
			const FQuat Rotation = FQuat::Slerp(InspectFlightStart.GetRotation(), FQuat::Identity, Ease);
			InspectedItem->SetActorRelativeTransform(FTransform(Rotation, Location, InspectFlightStart.GetScale3D()));
		}
		else
		{
			InspectFlightAlpha = 1.0f;
		}
	}

	// back to its place, in world space
	if (ReturningItem)
	{
		if (IsValid(ReturningItem))
		{
			ReturnAlpha = FMath::Min(ReturnAlpha + DeltaTime / BlendTime, 1.0f);
			const float Ease = FMath::SmoothStep(0.0f, 1.0f, ReturnAlpha);

			const FVector Location = FMath::Lerp(ReturnStart.GetLocation(), ReturnTarget.GetLocation(), static_cast<double>(Ease));
			const FQuat Rotation = FQuat::Slerp(ReturnStart.GetRotation(), ReturnTarget.GetRotation(), Ease);
			ReturningItem->SetActorLocationAndRotation(Location, Rotation);

			if (ReturnAlpha >= 1.0f)
			{
				FinishReturn();
			}
		}
		else
		{
			ReturningItem = nullptr;
		}
	}

	if (InspectFlightAlpha >= 1.0f && !ReturningItem)
	{
		SetComponentTickEnabled(false);
	}
}

void UInteractionComponent::StartReturn(AItemBase* Item)
{
	FinishReturn();

	Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	ReturningItem = Item;
	ReturnStart = Item->GetActorTransform();
	ReturnTarget = InspectRestoreTransform;
	bReturnCollision = bInspectRestoreCollision;
	bReturnSimulatePhysics = bInspectRestoreSimulatePhysics;
	ReturnAlpha = 0.0f;

	SetComponentTickEnabled(true);
}

void UInteractionComponent::FinishReturn()
{
	AItemBase* Item = ReturningItem;
	ReturningItem = nullptr;
	ReturnAlpha = 1.0f;

	if (!IsValid(Item))
	{
		return;
	}

	Item->SetActorTransform(ReturnTarget);
	Item->SetActorEnableCollision(bReturnCollision);

	if (bReturnSimulatePhysics)
	{
		if (UStaticMeshComponent* ItemMesh = Item->GetMesh())
		{
			ItemMesh->SetSimulatePhysics(true);
		}
	}
}

UCameraComponent* UInteractionComponent::ResolveCamera()
{
	if (CachedCamera)
	{
		return CachedCamera;
	}

	if (const AHorrorTemplateCharacter* Character = Cast<AHorrorTemplateCharacter>(GetOwner()))
	{
		CachedCamera = Character->GetFirstPersonCameraComponent();
	}

	return CachedCamera;
}

UInventoryComponent* UInteractionComponent::GetInventory() const
{
	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(OwnerPawn->GetController()))
		{
			return PlayerController->GetInventory();
		}
	}

	return nullptr;
}

APlayerController* UInteractionComponent::ResolveInteractingController() const
{
	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		return Cast<APlayerController>(OwnerPawn->GetController());
	}

	return nullptr;
}

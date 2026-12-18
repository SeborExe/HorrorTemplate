// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "InteractionComponent.generated.h"

class AItemBase;
class AInteractiveObject;
class ANoteItem;
class APawn;
class APlayerController;
class UCameraComponent;
class UInventoryComponent;

/** Broadcast when the item under the crosshair changes. Item is null when nothing is focused */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFocusedItemChangedDelegate, AItemBase*, Item);

/** Broadcast when the player enters or leaves item inspection */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInspectStateChangedDelegate, bool, bInspecting);

/** Broadcast when reading a note starts / stops and when the page changes. Note is null when reading stopped */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FReadingChangedDelegate, bool, bReading, ANoteItem*, Note, int32, Page);

/** Broadcast when the IInteractableInterface actor under the crosshair changes (null when none), and again after it's used */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFocusedInteractableChangedDelegate, AActor*, Interactable);

/**
 *  First person interaction, meant to live on the player pawn.
 *  Runs a periodic line trace from the camera; the AItemBase under the crosshair
 *  is highlighted (AItemBase::Highlight / Unhighlight).
 *  Interact (E) with a focused item lifts it in front of the camera for inspection;
 *  while inspecting, look input rotates the item instead of the player - only while
 *  the rotate key (LMB) is held when bRequireDragToRotate is on (SetInspectDragging).
 *  Interact again picks the item up into the inventory; Cancel (Esc) puts it back.
 *  When no item is focused, an actor implementing IInteractableInterface (C++ or
 *  Blueprint) under the crosshair is focused instead: highlighted through
 *  SetInteractionHighlight and used through OnInteract on Interact.
 *  Notes (ANoteItem): Interact while inspecting one starts reading (the HUD shows the text,
 *  TurnPage flips pages); Interact or Cancel stop reading and go back to inspecting.
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Constructor */
	UInteractionComponent();

	/** Broadcast when the focused item changes */
	UPROPERTY(BlueprintAssignable, Category="Interaction")
	FFocusedItemChangedDelegate OnFocusedItemChanged;

	/** Broadcast when inspection starts or ends */
	UPROPERTY(BlueprintAssignable, Category="Interaction")
	FInspectStateChangedDelegate OnInspectStateChanged;

	/** Broadcast when the focused interactable changes, and again right after it's used so prompts can refresh */
	UPROPERTY(BlueprintAssignable, Category="Interaction")
	FFocusedInteractableChangedDelegate OnFocusedInteractableChanged;

	/** Broadcast when reading a note starts / stops and on every page turn */
	UPROPERTY(BlueprintAssignable, Category="Interaction")
	FReadingChangedDelegate OnReadingChanged;

protected:

	/** Seconds between focus traces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta = (ClampMin = 0.01, ClampMax = 1, Units = "s"))
	float FocusCheckInterval = 0.05f;

	/** Reach of the focus trace from the camera */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta = (ClampMin = 0, ClampMax = 2000, Units = "cm"))
	float TraceDistance = 250.0f;

	/** Collision channel used by the focus trace */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** Distance in front of the camera the item sits at while inspected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta = (ClampMin = 0, ClampMax = 200, Units = "cm"))
	float InspectDistance = 40.0f;

	/** Seconds the item takes to fly up in front of the camera when inspected, and back to its place when put down. 0 = snap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float InspectBlendTime = 0.25f;

	/** Degrees of item rotation per unit of look input while inspecting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta = (ClampMin = 0, ClampMax = 20))
	float InspectRotationSpeed = 1.0f;

	/** Inspected items only turn while the rotate key (LMB) is held - SetInspectDragging. Off = any look input turns them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	bool bRequireDragToRotate = true;

	/** Camera the trace originates from. Resolved on BeginPlay */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> CachedCamera;

	/** Item currently under the crosshair, if any */
	UPROPERTY(Transient)
	TObjectPtr<AItemBase> FocusedItem;

	/** Item currently held in front of the camera for inspection, if any */
	UPROPERTY(Transient)
	TObjectPtr<AItemBase> InspectedItem;

	/** Actor under the crosshair that implements IInteractableInterface, if any. Mutually exclusive with FocusedItem */
	UPROPERTY(Transient)
	TObjectPtr<AActor> FocusedInteractable;

	/** True while inspecting an item */
	bool bIsInspecting = false;

	/** True while the inspected item is a note being read */
	bool bIsReading = false;

	/** True while the rotate key is held during inspection */
	bool bInspectDragging = false;

	/** Page shown while reading */
	int32 ReadPage = 0;

	/** World transform to restore the inspected item to on cancel */
	FTransform InspectRestoreTransform;

	/** Collision enabled state to restore the inspected item to on cancel */
	bool bInspectRestoreCollision = true;

	/** Physics simulation state to restore the inspected item to on cancel */
	bool bInspectRestoreSimulatePhysics = false;

	/** Handle for the periodic focus trace */
	FTimerHandle FocusTimer;

	/** Inspected item's pose relative to the camera when its fly-in started */
	FTransform InspectFlightStart;

	/** 0 = fly-in started .. 1 = in front of the camera */
	float InspectFlightAlpha = 1.0f;

	/** Item flying back to its place after inspection (collision / physics come back on arrival) */
	UPROPERTY(Transient)
	TObjectPtr<AItemBase> ReturningItem;

	/** World pose the returning item started from / goes to */
	FTransform ReturnStart;
	FTransform ReturnTarget;

	/** Collision / physics to give the returning item back on arrival */
	bool bReturnCollision = true;
	bool bReturnSimulatePhysics = false;

	/** 0 = return started .. 1 = back in place */
	float ReturnAlpha = 1.0f;

	/** Active SetInteractionBlocked(true) calls */
	int32 InteractionBlockCount = 0;

	/** Hold-capable object the Interact key is held on (kept even if the crosshair slips off it) */
	TWeakObjectPtr<AInteractiveObject> HeldObject;

	/** Ends the hold on HeldObject. bCancelled: not a release (blocked, inspection) - no tap action */
	void EndHold(bool bCancelled);

public:

	/**
	 *  Context action bound to the Interact key (pressed). Focused item -> inspect; inspecting -> pick up;
	 *  focused interactable -> On Interact, or for objects that support holding (doors) the hold begins
	 */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void Interact();

	/** Interact key released: ends a hold started by Interact (a short press counts as a tap there) */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void StopInteract();

	/** Puts the inspected item back where it was and leaves inspection. While reading, only stops reading */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void CancelInspect();

	/** Starts reading the inspected note. No-op when not inspecting a note */
	UFUNCTION(BlueprintCallable, Category="Interaction|Note")
	void StartReading();

	/** Stops reading, back to inspecting the note */
	UFUNCTION(BlueprintCallable, Category="Interaction|Note")
	void StopReading();

	/** Turns the page while reading: +1 next, -1 previous (clamped) */
	UFUNCTION(BlueprintCallable, Category="Interaction|Note")
	void TurnPage(int32 Direction);

	/** Returns true while a note is being read */
	UFUNCTION(BlueprintPure, Category="Interaction|Note")
	bool IsReading() const { return bIsReading; }

	/** Returns the page shown while reading */
	UFUNCTION(BlueprintPure, Category="Interaction|Note")
	int32 GetReadPage() const { return ReadPage; }

	/** Returns the note being read, or null */
	UFUNCTION(BlueprintPure, Category="Interaction|Note")
	ANoteItem* GetReadNote() const;

	/** Rotates the inspected item from look input. No-op when not inspecting, or not dragging with bRequireDragToRotate */
	void AddInspectRotation(float Yaw, float Pitch);

	/** Rotate key (LMB) pressed / released during inspection. Ignored (and cleared) when not inspecting or while reading */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void SetInspectDragging(bool bDragging);

	/** True while the rotate key is held during inspection */
	UFUNCTION(BlueprintPure, Category="Interaction")
	bool IsInspectDragging() const { return bInspectDragging; }

	/** Returns true while an item is being inspected */
	UFUNCTION(BlueprintPure, Category="Interaction")
	bool IsInspecting() const { return bIsInspecting; }

	/** Returns the item under the crosshair, or null */
	UFUNCTION(BlueprintPure, Category="Interaction")
	AItemBase* GetFocusedItem() const { return FocusedItem; }

	/** Returns the item being inspected, or null */
	UFUNCTION(BlueprintPure, Category="Interaction")
	AItemBase* GetInspectedItem() const { return InspectedItem; }

	/** Returns the IInteractableInterface actor under the crosshair, or null */
	UFUNCTION(BlueprintPure, Category="Interaction")
	AActor* GetFocusedInteractable() const { return FocusedInteractable; }

	/**
	 *  Blocks interaction (scripted scenes): no focus, no prompt, Interact does nothing.
	 *  Counted - every true needs a false. USceneControlComponent::LockControls uses it
	 */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	void SetInteractionBlocked(bool bBlocked);

	/** True while at least one block is active */
	UFUNCTION(BlueprintPure, Category="Interaction")
	bool IsInteractionBlocked() const { return InteractionBlockCount > 0; }

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Runs only while an item flies to the camera or back to its place */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Starts flying the item (just detached) back to InspectRestoreTransform */
	void StartReturn(AItemBase* Item);

	/** Puts the returning item in place at once and gives it its collision / physics back */
	void FinishReturn();

	/** Periodic trace from the camera that updates the focused item */
	void UpdateFocus();

	/** Swaps the focused item, driving Highlight / Unhighlight and the delegate */
	void SetFocusedItem(AItemBase* NewItem);

	/** Swaps the focused interactable, driving SetInteractionHighlight and the delegate */
	void SetFocusedInteractable(AActor* NewInteractable);

	/** Detaches the item from the camera and puts it back where inspection started */
	void RestoreInspectedItem(AItemBase* Item);

	/** Lifts the focused item in front of the camera */
	void BeginInspect();

	/** Moves the inspected item actor into the inventory (keeping its state) and auto equips it. Puts it back if there's no inventory */
	void ConfirmPickup();

	/** Returns the pawn's first person camera */
	UCameraComponent* ResolveCamera();

	/** Returns the inventory on the owning player controller, or null */
	UInventoryComponent* GetInventory() const;

	/** Returns the player controller possessing the owning pawn, or null */
	APlayerController* ResolveInteractingController() const;
};

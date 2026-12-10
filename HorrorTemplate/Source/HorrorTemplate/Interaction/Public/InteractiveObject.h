// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "InteractableInterface.h"
#include "SaveKitSaveable.h"
#include "MonologueTypes.h"
#include "InteractiveObject.generated.h"

class AItemBase;
class APlayerController;
class UPrimitiveComponent;

/**
 *  Abstract base class for world actors the player interacts with directly
 *  (doors, levers, switches, ...) - as opposed to AItemBase, which is picked up
 *  / inspected through UInteractionComponent.
 *
 *  Provides:
 *   - an optional lock: set RequiredItemTag (e.g. Item.Key.Basement) and the player
 *     needs an inventory item with exactly that ItemTag to use it;
 *   - a Custom Depth outline while focused (same stencil approach as AItemBase);
 *   - prompt text: InteractionText, LockedText (locked, item missing), UseItemText (locked,
 *     the player holds the required item, e.g. "Use Key");
 *   - a "Interaction Denied" event when the player tries a locked object without the item
 *     (rattle the handle, play a sound, show a line of text);
 *   - quest events Event.Interact.Used / .Unlocked / .Denied with InteractableTag as context;
 *   - comments: UseComment (used) / DeniedComment (locked, "It's locked...") - the player character
 *     says an asset or one line typed here, never over another monologue (If Silent);
 *   - saving (SaveKit): bUnlocked and every Blueprint variable marked SaveGame are saved
 *     with the level; "State Restored" fires after loading, to snap the object into its
 *     saved state (e.g. a door that was left open).
 *
 *  C++ subclasses override PerformInteract; IsInteractionRefused adds their own reason to refuse
 *  (e.g. a bolted door) and HandleInteractionDenied their own feedback. Blueprint subclasses implement the
 *  "Interacted" event - do NOT override the interface's "On Interact" event in a
 *  Blueprint subclass, that would bypass the lock check.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AInteractiveObject : public AActor, public IInteractableInterface, public ISaveKitSaveable
{
	GENERATED_BODY()

protected:

	/**
	 *  Identifies this object to quests, e.g. Object.Door.Basement. Sent as the context tag of
	 *  Event.Interact.Used / .Unlocked / .Denied, so a quest objective can wait for this exact object.
	 *  Leave empty if no quest cares about it
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTag InteractableTag;

	/** Prompt text while usable, e.g. "Open" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FText InteractionText;

	/** Prompt text while locked and the player doesn't have the required item, e.g. "Locked". Falls back to InteractionText when empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Lock")
	FText LockedText;

	/** Prompt text while locked and the player holds the required item, e.g. "Use Key". Falls back to LockedText when empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Lock")
	FText UseItemText;

	/** Item tag the player must hold to use this object, e.g. Item.Key.Basement. Leave empty for no lock */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Lock")
	FGameplayTag RequiredItemTag;

	/** If true, the required item is removed from the inventory when it's used */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Lock")
	bool bConsumeRequiredItem = false;

	/** If true, the lock opens for good the first time the required item is used. If false, the item is needed every time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Lock")
	bool bStayUnlocked = true;

	/** True once the lock has been opened for good. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category="Interaction|Lock")
	bool bUnlocked = false;

	/** Said when the object is used (after it did its thing). By default once per playthrough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Comments")
	FMonologueComment UseComment;

	/** Said when the player tries it and it won't budge (locked, bolted). Untick Only Once to hear it every time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction|Comments")
	FMonologueComment DeniedComment;

	/** Stencil value written to the Custom Depth buffer while focused. Read by the outline post process material */
	UPROPERTY(EditAnywhere, Category="Interaction|Highlight", meta = (ClampMin = 0, ClampMax = 255))
	int32 HighlightStencilValue = 1;

	/** Primitive components that get the outline. Gathered on BeginPlay */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> HighlightComponents;

public:

	/** Constructor */
	AInteractiveObject();

	// IInteractableInterface
	virtual void OnInteract_Implementation(APlayerController* InteractingController) override;
	virtual void SetInteractionHighlight_Implementation(bool bHighlighted) override;
	virtual FText GetInteractionText_Implementation() const override;

	/**
	 *  False = nothing to do here right now: the object isn't focused (no outline, no prompt) and E
	 *  does nothing, e.g. a fuse box that has power. Checked on every focus update. Blueprint subclasses
	 *  may override it; C++ subclasses override IsInteractionAvailable_Implementation
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction")
	bool IsInteractionAvailable() const;
	virtual bool IsInteractionAvailable_Implementation() const { return true; }

	/** Returns true while the object needs an item the player hasn't used on it yet */
	UFUNCTION(BlueprintPure, Category="Interaction|Lock")
	bool IsLocked() const { return RequiredItemTag.IsValid() && !bUnlocked; }

	/** Returns the required item from this player's inventory, or null when they don't have it (or there is no lock) */
	UFUNCTION(BlueprintPure, Category="Interaction|Lock")
	AItemBase* FindRequiredItem(const APlayerController* PlayerController) const;

	/** Opens the lock for good without needing the item, e.g. from a scripted event */
	UFUNCTION(BlueprintCallable, Category="Interaction|Lock")
	void Unlock();

	// ISaveKitSaveable. Blueprint subclasses use "State Restored" instead of overriding "On Save Data Loaded"
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** Gathers the outline components */
	virtual void BeginPlay() override;

	/** The actual behaviour, run once the lock check passed. Calls the "Interacted" Blueprint event; C++ subclasses override and call Super */
	virtual void PerformInteract(APlayerController* InteractingController);

public:

	/**
	 *  Hold support (C++ subclasses, e.g. doors): when true, the Interact key calls BeginHoldInteract on
	 *  press and EndHoldInteract on release instead of On Interact. The object decides what a tap and a
	 *  hold do; run the normal path (lock check, Interacted) with Execute_OnInteract
	 */
	virtual bool SupportsHoldInteraction() const { return false; }

	/** Interact key pressed on this object */
	virtual void BeginHoldInteract(APlayerController* InteractingController) {}

	/** Interact key released (bCancelled = interaction was blocked / interrupted, not a real release) */
	virtual void EndHoldInteract(APlayerController* InteractingController, bool bCancelled) {}

protected:

	/** Subclass reason to refuse interaction besides the key lock (e.g. a bolted door). Refused = denied like a missing key */
	virtual bool IsInteractionRefused(const APlayerController* InteractingController) const { return false; }

	/** Locked / refused: fires "Interaction Denied" and Event.Interact.Denied. C++ subclasses add feedback and call Super */
	virtual void HandleInteractionDenied(APlayerController* InteractingController);

	/** Blueprint behaviour of the object (open the door, pull the lever, ...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Interaction", meta = (DisplayName = "Interacted"))
	void BP_OnInteracted(APlayerController* InteractingController);

	/**
	 *  The player tried to use the object while locked and without the required item.
	 *  Put the feedback here: rattle the handle (animation / timeline), a locked sound, a line of text
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="Interaction|Lock", meta = (DisplayName = "Interaction Denied"))
	void BP_OnInteractDenied(APlayerController* InteractingController);

	/** The lock was opened for good (by the required item or by Unlock). InteractingController is null for Unlock */
	UFUNCTION(BlueprintImplementableEvent, Category="Interaction|Lock", meta = (DisplayName = "Unlocked"))
	void BP_OnUnlocked(APlayerController* InteractingController);

	/**
	 *  Saved values (bUnlocked, Blueprint variables marked SaveGame) were loaded into this object.
	 *  Snap it into that state without animation, e.g. set an open door's rotation directly
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="Interaction|Save", meta = (DisplayName = "State Restored"))
	void BP_OnStateRestored();

	/** Reports a quest event with InteractableTag (plus ExtraContext) as context. InstigatorActor may be null */
	void ReportQuestEvent(const FGameplayTag& EventTag, AActor* InstigatorActor, const FGameplayTag& ExtraContext = FGameplayTag()) const;

	/** Passes focus highlight changes to Blueprint for extra feedback */
	UFUNCTION(BlueprintImplementableEvent, Category="Interaction|Highlight", meta = (DisplayName = "Highlight Changed"))
	void BP_OnHighlightChanged(bool bHighlighted);
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorTemplateCharacter.h"
#include "ItemTypes.h"
#include "SaveKitSaveable.h"
#include "HorrorPlayerPawn.generated.h"

class UInputAction;
class UInteractionComponent;
class UHeadBobComponent;
class UFearComponent;
class UFocusZoomComponent;
class UHidingComponent;
class UInventoryComponent;
class UHorrorPhoneComponent;
class AItemBase;
class AFuseBox;
struct FInputActionValue;

/**
 *  First person player pawn for the Horror game.
 *  Builds on AHorrorTemplateCharacter: capsule, first person mesh, head-socket
 *  camera and the Enhanced Input move / look / jump bindings.
 *  Adds hold-to-sprint: the pawn walks at WalkSpeed by default and moves at
 *  SprintSpeed while the sprint action is held.
 *  Carries the interaction component, which drives item focus / inspection; look
 *  and movement input are suppressed here while an item is being inspected.
 *  Listens to the controller's inventory and forwards hand equip changes to any
 *  UHorrorPlayerAnimInstance on its meshes, which pick the hand hold poses.
 *  Phone (UHorrorPhoneComponent on the controller): TAB takes it out / puts it away. While its UI is open the look
 *  is locked, walking is slower (no sprint), arrows / wheel navigate, LMB / E select, RMB / Esc go back; held as a
 *  flashlight RMB switches its LED. No dropping while the phone is out.
 *  Fuse box minigame (AFuseBox sets FuseMinigame): look turns the box's camera, LMB / E flip the aimed switch, Esc
 *  steps back; the phone, journal, zoom, crouch and drop are off.
 *  Saving (SaveKit): global record "PlayerPawn" with its transform, restored only when
 *  a save is loaded - after a map change the pawn stays at the PlayerStart.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AHorrorPlayerPawn : public AHorrorTemplateCharacter, public ISaveKitSaveable
{
	GENERATED_BODY()

protected:

	/** Sprint Input Action. Bound to Started / Completed for hold-to-sprint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> SprintAction;

	/** Interact Input Action (E). Focus an item to inspect it, then again to pick it up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> InteractAction;

	/** Cancel Input Action (Esc). Closes the journal, stops reading a note, or puts an inspected item back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> CancelAction;

	/** Journal Input Action (J). Opens / closes the journal (UJournalComponent on the controller) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> JournalAction;

	/** Focus zoom Input Action (Q, no triggers). Held = take a closer look (slight zoom) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> ZoomAction;

	/** Crouch Input Action (C / Left Ctrl, no triggers). Hold to crouch, or a toggle with bToggleCrouch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> CrouchAction;

	/** Crouch is a toggle (press = down, press again = up) instead of hold. Set by the settings (Toggle Crouch) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement")
	bool bToggleCrouch = false;

	/** Look speed multiplier (settings: Mouse Sensitivity) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input", meta = (ClampMin = 0.05))
	float LookSensitivity = 1.0f;

	/** Inverted vertical look (settings: Invert Y) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	bool bInvertLookY = false;

	/** Drop Input Action (G, no triggers). Tap = drop the held item (right hand, else left); hold = throw, harder the longer it's held */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> DropAction;

	/** Holding G shorter than this is a drop, longer is a throw */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0, Units = "s"))
	float DropHoldThreshold = 0.2f;

	/** Speed of a dropped item (forward, on top of the player's own movement) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0, Units = "cm/s"))
	float DropSpeed = 120.0f;

	/** Throw speed right after the threshold / at full charge */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0, Units = "cm/s"))
	float MinThrowSpeed = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0, Units = "cm/s"))
	float MaxThrowSpeed = 1400.0f;

	/**
	 *  Items up to this mass are thrown at full speed. Heavier ones go slower: speed × (ThrowFullSpeedMass / Mass)^ThrowMassExponent,
	 *  so a 10 kg box with the defaults flies at a tenth of the speed. Mass = the item mesh's physics mass (Mass in Kg override)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0.01, Units = "kg"))
	float ThrowFullSpeedMass = 1.0f;

	/** 1 = like a push of fixed strength (speed halves when the mass doubles); 0.5 = gentler falloff; 0 = mass ignored */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0, ClampMax = 2))
	float ThrowMassExponent = 1.0f;

	/** Seconds of holding (after the threshold) to reach MaxThrowSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 0.05, Units = "s"))
	float ThrowChargeTime = 0.8f;

	/** Throws aim this much above the crosshair, so a throw at the crosshair arcs onto it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = -45, ClampMax = 45, Units = "deg"))
	float ThrowUpAngle = 6.0f;

	/** How far in front of the camera the item is released (pulled back if a wall is closer) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Drop", meta = (ClampMin = 10, Units = "cm"))
	float DropDistance = 55.0f;

	/** World time G went down, or < 0 when it isn't held */
	double DropPressTime = -1.0;

	/** Use Left Hand Input Action (LMB). Activates UseItem on the left hand's item, or a two handed item */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> UseLeftAction;

	/** Use Right Hand Input Action (RMB). Activates UseItem on the right hand's item */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> UseRightAction;

	/** Phone Input Action (TAB, no triggers). Press = take out / switch mode, hold = put away at once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> PhoneAction;

	/** Phone navigation Input Action (Axis2D: arrows = X / Y, mouse wheel = X). Only used while the phone UI is open */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
	TObjectPtr<UInputAction> PhoneNavigateAction;

	/** Ground speed while walking. Applied to MaxWalkSpeed on spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkSpeed = 150.0f;

	/** Ground speed while the sprint action is held */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float SprintSpeed = 400.0f;

	/** Drives item focus highlighting and inspection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInteractionComponent> Interaction;

	/** Camera bob and footsteps */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHeadBobComponent> HeadBob;

	/** Fear level and its screen / sound effects */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UFearComponent> Fear;

	/** Q: slight zoom to take a closer look */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UFocusZoomComponent> FocusZoom;

	/** Hiding in wardrobes / under beds (AHidingSpot): hidden state, breath */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHidingComponent> Hiding;

	/** Inventory of the current controller whose equip changes drive the hand hold poses */
	TWeakObjectPtr<UInventoryComponent> BoundInventory;

	/** The fuse box whose switch minigame the player is in (set by the box) */
	TWeakObjectPtr<AFuseBox> FuseMinigame;

public:

	/** Constructor */
	AHorrorPlayerPawn();

	/** Returns the interaction component */
	UFUNCTION(BlueprintPure, Category="Interaction")
	UInteractionComponent* GetInteraction() const { return Interaction; }

	/** Returns the head bob / footsteps component */
	UFUNCTION(BlueprintPure, Category="Camera")
	UHeadBobComponent* GetHeadBob() const { return HeadBob; }

	/** Returns the fear component */
	UFUNCTION(BlueprintPure, Category="Fear")
	UFearComponent* GetFear() const { return Fear; }

	/** Returns the focus zoom component */
	UFUNCTION(BlueprintPure, Category="Camera")
	UFocusZoomComponent* GetFocusZoom() const { return FocusZoom; }

	/** Returns the hiding component */
	UFUNCTION(BlueprintPure, Category="Hiding")
	UHidingComponent* GetHiding() const { return Hiding; }

	/** The fuse box whose switch minigame the player is in, or null */
	UFUNCTION(BlueprintPure, Category="Fuse Box")
	AFuseBox* GetFuseMinigame() const;

	/** Called by AFuseBox when the player steps up to it (Box) or back (null): routes look / LMB / E / Esc to it */
	void SetFuseMinigame(AFuseBox* Box);

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;

protected:

	/** Applies the default walk speed */
	virtual void BeginPlay() override;

	/** Rebinds the hand hold poses to the new controller's inventory */
	virtual void NotifyControllerChanged() override;

	/** Unbinds from the inventory */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Forwards an equip change to the anim instances of both meshes */
	UFUNCTION()
	void HandleEquippedChanged(EItemEquipHand Hand, AItemBase* Item);

	/** Unbinds from BoundInventory and clears the hold poses */
	void UnbindInventory();

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	/** Rotates the inspected item instead of the player while inspecting */
	virtual void DoAim(float Yaw, float Pitch) override;

	/** Suppressed while inspecting an item */
	virtual void DoMove(float Right, float Forward) override;

	/** Suppressed while inspecting an item */
	virtual void DoJumpStart() override;

	/** Space released: stops holding the breath in a hiding spot */
	virtual void DoJumpEnd() override;

	/** E pressed / released: leaves a hiding spot, else the interaction component */
	virtual void DoInteractPressed();
	virtual void DoInteractReleased();

	/** LMB released: stops peeking in a hiding spot */
	virtual void DoUseLeftReleased();

	/** Raises the movement speed to SprintSpeed. Also callable from touch UI */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoStartSprint();

	/** Restores the movement speed to WalkSpeed. Also callable from touch UI */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoStopSprint();

	/** Activates UseItem on the left hand's item (or a two handed item). Also callable from touch UI */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoUseLeftHand();

	/** Activates UseItem on the right hand's item. Also callable from touch UI */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoUseRightHand();

	/** Esc: closes the journal, else stops reading / puts the inspected item back, else opens the pause menu */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCancel();

	/** J: opens / closes the journal */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoToggleJournal();

	/** Q pressed / released: focus zoom (not while inspecting or in the journal) */
	virtual void DoZoomPressed();
	virtual void DoZoomReleased();

	/** Crouch key pressed / released */
	virtual void DoCrouchPressed();
	virtual void DoCrouchReleased();

	/** G pressed: starts timing a drop / throw */
	virtual void DoDropPressed();

	/** G released: drops (short press) or throws (held) the item in the right hand, else the left */
	virtual void DoDropReleased();

	/** TAB pressed / released: the phone */
	virtual void DoPhonePressed();
	virtual void DoPhoneReleased();

	/** Arrows / wheel: phone UI navigation */
	void DoPhoneNavigate(const FInputActionValue& Value);
	void DoPhoneNavigateReleased();

	/** The controller's phone, or null */
	UHorrorPhoneComponent* GetPhoneComponent() const;

public:

	/** Look speed multiplier and inverted vertical look (from the settings) */
	UFUNCTION(BlueprintCallable, Category="Input")
	void SetLookSettings(float Sensitivity, bool bInvert);

	/** Crouch key toggles (true) or is held (false). Turning the toggle off while crouched stands up */
	UFUNCTION(BlueprintCallable, Category="Movement")
	void SetToggleCrouch(bool bToggle);

	/** Crouches (bCrouch) or stands up. Standing waits until there is room above (the engine retries every frame) */
	UFUNCTION(BlueprintCallable, Category="Movement")
	void SetCrouching(bool bCrouch);

	/** Drops (Charge < 0) or throws (Charge 0..1 = Min..Max Throw Speed) the held item. Right hand, else left. Returns false with empty hands */
	UFUNCTION(BlueprintCallable, Category="Drop")
	bool DropHeldItem(float Charge = -1.0f);

	/** 0..1 throw charge while G is held past the threshold, else -1 (for a HUD charge bar) */
	UFUNCTION(BlueprintPure, Category="Drop")
	float GetThrowCharge() const;

protected:
};

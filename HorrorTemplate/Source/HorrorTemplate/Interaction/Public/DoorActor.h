// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "InteractiveObject.h"
#include "DoorActor.generated.h"

class UCameraShakeBase;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  A hinged door. A short press of E opens / closes it with a smooth swing (pressing again
 *  mid-swing reverses it). Holding E eases it open slowly for as long as the key is held - peek,
 *  let go and it stays ajar, keep holding and it opens fully; holding on a fully open door eases
 *  it shut. A tap on an ajar door closes it.
 *  Everything from AInteractiveObject still applies: key lock (RequiredItemTag), outline,
 *  prompt texts, quest events, saving.
 *
 *  Set up (Blueprint subclass): put the door leaf mesh on DoorMesh and move it so the Hinge
 *  sits on the hinge edge; optional Frame mesh. The swing side is worked out from where the leaf
 *  is relative to the hinge, so the mesh may be modelled along any horizontal axis.
 *  If it swings towards the player instead of away, tick bInvertOpenDirection.
 *  Ready meshes: SourceArt/Doors/SM_Door_Leaf.glb + SM_Door_Frame.glb (pivot on the hinge edge,
 *  same origin for both - everything at relative 0).
 *
 *  Scripting: Open / Close / Toggle, Open To (ajar, e.g. a door creaking open by itself),
 *  Slam (fast close, sound, camera shake fading with distance), Set Bolted (locked shut - from a
 *  scripted event or an ADoorBolt on the inside). A bolted or key-locked door rattles when tried:
 *  LockedSound, a few tugs of the leaf against the latch towards the player's opening side, a tiny
 *  camera jolt, then "Interaction Denied". Trying again mid-rattle restarts it.
 *
 *  The leaf doesn't cut the NavMesh (AI walks through doorways and opens doors itself); the frame does.
 *
 *  Quest events: Event.Door.Opened (swing starts opening) / Event.Door.Closed (fully shut),
 *  context InteractableTag. Saved: open amount, swing side, bolted. Loading snaps the door into place.
 *  Ticks only while swinging or rattling.
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API ADoorActor : public AInteractiveObject
{
	GENERATED_BODY()

public:

	ADoorActor();

	/** Opens fully. FromActor (e.g. the player) picks the swing side when bOpenAwayFromPlayer; null = keep the last side */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Open(AActor* FromActor = nullptr);

	/** Closes fully */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Close();

	/** Opens when closed / closing, closes when open / opening */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Toggle(AActor* FromActor = nullptr);

	/** Swings to Alpha (0 closed .. 1 fully open) over Time seconds, e.g. 0.15 over 2 s = creaks ajar. Time < 0 = the normal open / close time */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void OpenTo(float Alpha, float Time = -1.0f, AActor* FromActor = nullptr);

	/** Shuts fast with SlamSound and SlamShake. bBoltAfter: also bolt it (the door locks itself) */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Slam(bool bBoltAfter = false);

	/** Bolts / unbolts the door. A bolted door can't be opened from either side. bPlaySound: BoltSound */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetBolted(bool bNewBolted, bool bPlaySound = true);

	/** Someone (FromActor, e.g. the stalker) tries a door that won't open: LockedSound + the leaf rattles, no camera shake */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Rattle(AActor* FromActor = nullptr);

	/** Open or opening (target above 0) */
	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsOpen() const { return TargetAlpha > 0.0f; }

	/** Fully shut and not moving */
	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsClosed() const { return TargetAlpha <= 0.0f && CurrentAlpha <= 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsMoving() const { return bSwinging; }

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsBolted() const { return bBolted; }

	/** 0 closed .. 1 fully open, right now */
	UFUNCTION(BlueprintPure, Category = "Door")
	float GetOpenAlpha() const { return CurrentAlpha; }

	// IInteractableInterface
	virtual FText GetInteractionText_Implementation() const override;

	// AInteractiveObject hold support: tap = toggle, hold = ease open / shut
	virtual bool SupportsHoldInteraction() const override { return true; }
	virtual void BeginHoldInteract(APlayerController* InteractingController) override;
	virtual void EndHoldInteract(APlayerController* InteractingController, bool bCancelled) override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> DoorRoot;

	/** Optional frame mesh (doesn't move) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Frame;

	/** Rotation point. Its rotation in the editor is the closed rotation */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Hinge;

	/** The door leaf, attached to the hinge */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DoorMesh;

	// --- swing

	/** Fully open angle, degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 1, ClampMax = 180, Units = "Degrees"))
	float OpenAngle = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 0, Units = "s"))
	float OpenTime = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 0, Units = "s"))
	float CloseTime = 0.7f;

	/** Easing exponent of the swing. 1 = linear, 2-3 = soft start and stop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 1))
	float SwingEaseExponent = 2.0f;

	/** How open the door is when the level starts, 0 closed .. 1 fully open (e.g. 0.2 = ajar) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door", meta = (ClampMin = 0, ClampMax = 1))
	float StartOpenAlpha = 0.0f;

	/** Swing away from whoever opens it, so it never hits the player. Off = always the same side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bOpenAwayFromPlayer = true;

	/** Flip the swing side (if the door opens towards the player instead of away, or into the wall) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door")
	bool bInvertOpenDirection = false;

	// --- hold to peek

	/** Shorter presses are taps (full open / close); longer ones start easing the door */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Peek", meta = (ClampMin = 0.05, ClampMax = 1, Units = "s"))
	float HoldThreshold = 0.2f;

	/** How fast a held door eases open / shut, in "door openings" per second (0.35 = about 3 s to fully open) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Peek", meta = (ClampMin = 0.05))
	float PeekSpeed = 0.35f;

	/** Easing stops when the player gets farther than this from the hinge, cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Peek", meta = (ClampMin = 50, Units = "cm"))
	float MaxHoldDistance = 350.0f;

	// --- texts (InteractionText is not used by doors)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText OpenText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText CloseText;

	/** Prompt while bolted. Empty = LockedText */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Text")
	FText BoltedText;

	// --- sounds (played at the door leaf)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> OpenSound;

	/** When it shuts completely (the latch click) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> CloseSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> SlamSound;

	/** When a held door starts easing open / shut (a slow creak). Empty = silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> CreakSound;

	/** Tried while locked or bolted (handle rattle) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> LockedSound;

	/** Bolted / unbolted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound")
	TObjectPtr<USoundBase> BoltSound;

	// --- locked rattle

	/**
	 *  How far the leaf gives when tugged while locked, degrees: it jerks towards the side it would
	 *  open for that player and knocks back against the latch. 0 = no rattle
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Locked", meta = (ClampMin = 0, ClampMax = 10, Units = "Degrees"))
	float RattleAngle = 2.0f;

	/** Length of the whole rattle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Locked", meta = (ClampMin = 0.05, Units = "s"))
	float RattleTime = 0.5f;

	/** Tugs in one rattle (each a bit weaker than the one before) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Locked", meta = (ClampMin = 1, ClampMax = 6))
	int32 RattleCount = 3;

	/** Small camera jolt on the first tug. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Locked")
	TSubclassOf<UCameraShakeBase> RattleShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Locked", meta = (ClampMin = 0))
	float RattleShakeScale = 0.08f;

	// --- slam

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Slam", meta = (ClampMin = 0.01, Units = "s"))
	float SlamTime = 0.15f;

	/** Camera shake on slam, weaker with distance (full within 300 cm, none past 1500 cm). Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Slam")
	TSubclassOf<UCameraShakeBase> SlamShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Slam", meta = (ClampMin = 0))
	float SlamShakeScale = 0.35f;

	/**
	 *  Multiplies the door's noises for AI hearing: open 0.15, close 0.3, creak 0.1, locked rattle 0.4,
	 *  bolt 0.2, slam 1. 0 = a silent door for AI
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Door|Sound", meta = (ClampMin = 0, ClampMax = 2))
	float DoorNoiseScale = 1.0f;

	// --- saved state

	/** Where the door is heading / rests, 0..1. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Door|State")
	float TargetAlpha = 0.0f;

	/** Swing side, +1 / -1. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Door|State")
	float OpenSign = 1.0f;

	/** Bolted shut. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Door|State")
	bool bBolted = false;

	// --- Blueprint events

	/** Started opening */
	UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "Door Opening"))
	void BP_OnDoorOpening();

	/** Shut completely */
	UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "Door Closed"))
	void BP_OnDoorClosed();

	UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "Door Slammed"))
	void BP_OnDoorSlammed();

	UFUNCTION(BlueprintImplementableEvent, Category = "Door", meta = (DisplayName = "Bolted Changed"))
	void BP_OnBoltedChanged(bool bIsBolted);

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;
	virtual bool IsInteractionRefused(const APlayerController* InteractingController) const override;
	virtual void HandleInteractionDenied(APlayerController* InteractingController) override;

private:

	/** Starts a swing from the current position to NewTarget over Duration */
	void StartSwing(float NewTarget, float Duration);

	/** Picks the swing side so the door opens away from FromActor */
	void ChooseSwingSide(const AActor* FromActor);

	/** Puts the hinge at CurrentAlpha (+ rattle) */
	void ApplyRotation(float RattleOffset = 0.0f);

	/** Plays Sound at the leaf and makes a noise of NoiseLoudness × DoorNoiseScale (AI hearing, tag "Door"), sound asset or not */
	void PlayDoorSound(USoundBase* Sound, float NoiseLoudness) const;

	/** Fully shut: close sound, bolt if Slam asked for it, events */
	void HandleFullyClosed();

	/** Starts opening from shut: open events (the sound is chosen by the caller) */
	void HandleOpeningStarted();

	/** Hold timer and easing, from Tick */
	void UpdateHold(float DeltaSeconds);

	/** Stops a hold without a tap */
	void StopHold();

	TWeakObjectPtr<APlayerController> HoldController;
	float HoldElapsed = 0.0f;
	float HoldDirection = 1.0f;
	bool bHoldActive = false;
	bool bHoldEasing = false;

	/** Hinge rotation in the editor = closed */
	FRotator ClosedRotation = FRotator::ZeroRotator;

	float CurrentAlpha = 0.0f;
	float SwingStartAlpha = 0.0f;
	float SwingDuration = 0.0f;
	float SwingElapsed = 0.0f;
	float RattleElapsed = -1.0f;
	bool bSwinging = false;
	bool bBoltWhenShut = false;
};

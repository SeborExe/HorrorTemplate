// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractiveObject.h"
#include "FuseBox.generated.h"

class UStaticMeshComponent;
class UCameraComponent;
class USpotLightComponent;
class USoundBase;
class APawn;
class UCameraShakeBase;

/** One breaker of the fuse box minigame (runtime only, not reflected) */
struct FFuseBoxSwitch
{
	UStaticMeshComponent* Mesh = nullptr;
	int32 Number = 0;
	FQuat DownRotation = FQuat::Identity;
	/** 0 down .. 1 up, moves towards bUp */
	float Alpha = 0.0f;
	bool bUp = false;
};

/**
 *  Fuse box / breaker panel: owns the power of its Circuits (e.g. Power.House) and saves it.
 *
 *  Power outage: call Trip Power from a script (event trigger's "Event Triggered", level Blueprint,
 *  dialogue, ...). The lamps on those circuits sputter and die, PowerDownSound plays, the player gets
 *  FearOnPowerLoss and Event.Power.Lost is reported (context: the circuits + InteractableTag).
 *
 *  Fixing it: the player presses E on the box while the power is out. Set RequiredItemTag
 *  (e.g. Item.Fuse) to need a fuse - consumed by default and needed again after every outage
 *  (bStayUnlocked = false). Then the power comes back: PowerUpSound, Event.Power.Restored.
 *
 *  Minigame hook: untick bRestoreOnInteract - E then only fires "Fuse Box Used" (after the fuse
 *  check); run the minigame from there and call Restore Power when it is solved.
 *
 *  Lid (optional): give LidMesh a mesh with its pivot on the hinge (SM_FuseBox_Door). Then E on the
 *  closed box opens the lid first; with the lid open E fixes the power, and once there is power E
 *  closes the lid again. It swings LidOpenAngle around its own Z (negative = the other way).
 *  The lid state is saved. No mesh on LidMesh = no lid, E goes straight to the fuses.
 *
 *  Switch minigame (bUseSwitchMinigame): the breakers must be flipped up in the right order (a note in the world
 *  gives it). Switches are StaticMesh components of the Blueprint named Switch1, Switch2, ... (SwitchNamePrefix +
 *  their number); their editor rotation = down. SolutionOrder lists the numbers in order (empty = 1, 2, 3, ...); a
 *  switch not in it is a decoy. E on the box (fuse check first) puts the view on MinigameCamera: movement off, the
 *  mouse looks around a little, the switch under the screen centre gets the outline, LMB / E flips it, Esc steps back
 *  without penalty (flipped switches and the inserted fuse stay). A wrong switch: spark sound, a noise the stalker
 *  hears, a bit of fear, every switch snaps back down. The full order: power back, the view returns. Solved is saved;
 *  a later Trip Power resets the switches (bRepeatMinigameAfterOutage).
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AFuseBox : public AInteractiveObject
{
	GENERATED_BODY()

public:

	AFuseBox();

	// IInteractableInterface
	virtual void OnInteract_Implementation(APlayerController* InteractingController) override;
	virtual FText GetInteractionText_Implementation() const override;

	// AInteractiveObject: with a lid always (open / close); without one only when there is something to fix
	virtual bool IsInteractionAvailable_Implementation() const override;

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

	/** Power outage on all Circuits. bInstant: lamps go dark at once, no sound or fear */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box")
	void TripPower(bool bInstant = false);

	/** Power back on all Circuits (call it when a minigame is solved). bInstant: no sputter, no sound */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box")
	void RestorePower(bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "Fuse Box")
	bool IsPowered() const { return bPowered; }

	/** Opens or closes the lid. bInstant: snap, no sound */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Lid")
	void SetLidOpen(bool bOpen, bool bInstant = false);

	/** True while the lid is open or opening */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Lid")
	bool IsLidOpen() const { return bLidOpen; }

	/** LidMesh has a mesh */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Lid")
	bool HasLid() const;

	/** Puts this player into the switch minigame (view on MinigameCamera). False when it can't start (no switches, busy) */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Minigame")
	bool StartMinigame(APlayerController* InteractingController);

	/** Steps back from the box (Esc). bInstant: no camera blend (scripted interruptions) */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Minigame")
	void ExitMinigame(bool bInstant = false);

	/** LMB / E in the minigame: flips the switch under the screen centre */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Minigame")
	void FlipAimedSwitch();

	/** Flips a switch by its number (Switch3 = 3), as if the player clicked it. Ignored unless the minigame runs */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Minigame")
	void FlipSwitch(int32 SwitchNumber);

	/** All switches down, progress 0, not solved. bInstant: snap, no sound */
	UFUNCTION(BlueprintCallable, Category = "Fuse Box|Minigame")
	void ResetSwitches(bool bInstant = false);

	/** The player is at the box (until Esc / solved) */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Minigame")
	bool IsMinigameActive() const { return bMinigameActive; }

	/** The order was found (saved; cleared by the next outage with bRepeatMinigameAfterOutage) */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Minigame")
	bool IsMinigameSolved() const { return bMinigameSolved; }

	/** How many switches of the order are up right now */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Minigame")
	int32 GetMinigameProgress() const { return SolvedSteps; }

	/** Number of the switch under the screen centre, 0 = none */
	UFUNCTION(BlueprintPure, Category = "Fuse Box|Minigame")
	int32 GetAimedSwitch() const;

	UFUNCTION(BlueprintPure, Category = "Fuse Box|Minigame")
	int32 GetSwitchCount() const { return Switches.Num(); }

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FuseBoxMesh;

	/** The hinged lid. Pivot on the hinge; its editor rotation = closed. Leave the mesh empty for a box without a lid */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LidMesh;

	/** The view in the switch minigame (rest pose = editor transform). Aim it at the switches */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> MinigameCamera;

	/** Lights the switches during the minigame (the player's own light is put away with the body). Off outside it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpotLightComponent> MinigameLight;

	/** Circuits this box feeds, e.g. Power.House (covers Power.House.*). Lamps pick a circuit in their Lamp component */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuse Box")
	FGameplayTagContainer Circuits;

	/** Power at level start. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Fuse Box")
	bool bPowered = true;

	/** E restores the power right away. False = E fires "Fuse Box Used" and a minigame calls Restore Power */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box")
	bool bRestoreOnInteract = true;

	/** E while powered cuts the power (the player flips the main switch) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box")
	bool bPlayerCanCutPower = false;

	/** Lid open at level start. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Fuse Box|Lid")
	bool bLidOpen = false;

	/** How far the lid swings open, around its own Z. Negative = the other way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Lid", meta = (Units = "deg"))
	float LidOpenAngle = 110.0f;

	/** Seconds for a full open / close */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Lid", meta = (ClampMin = 0.05, Units = "s"))
	float LidSwingTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Lid")
	TObjectPtr<USoundBase> LidOpenSound;

	/** Played when the lid starts closing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Lid")
	TObjectPtr<USoundBase> LidCloseSound;

	/** Prompt while the lid is closed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText OpenLidText;

	/** Prompt while the lid is open and there is power (nothing to fix) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText CloseLidText;

	/** Fear added when the power goes out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnPowerLoss = 0.25f;

	/** Played when the power goes out (breaker snap, hum dying) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	TObjectPtr<USoundBase> PowerDownSound;

	/** Played when the power comes back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	TObjectPtr<USoundBase> PowerUpSound;

	/** Play the power sounds in 2D (heard everywhere) instead of at the box */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Sound")
	bool bPowerSoundsIn2D = true;

	/** Prompt while the power is out, e.g. "Restore power". Falls back to InteractionText */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText RestoreText;

	/** Prompt while powered, e.g. "Cut power" (only with bPlayerCanCutPower). Empty = no prompt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Text")
	FText PoweredText;

	/** The power went out (TripPower). Animate the lever, spark VFX, ... */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Power Lost"))
	void BP_OnPowerLost(bool bInstant);

	/** The power came back (RestorePower) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Power Restored"))
	void BP_OnPowerRestored(bool bInstant);

	/** The lid started opening (true) or closing (false). Also fires (bInstant) at level start and after loading */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Lid", meta = (DisplayName = "Lid Toggled"))
	void BP_OnLidToggled(bool bOpen, bool bInstant);

	/** E with bRestoreOnInteract off (fuse check passed): start the minigame here, call Restore Power when solved */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box", meta = (DisplayName = "Fuse Box Used"))
	void BP_OnFuseBoxUsed(APlayerController* InteractingController);

	/** E (after the fuse check) starts the switch minigame instead of restoring the power */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	bool bUseSwitchMinigame = false;

	/** Switches are the StaticMesh components named this + a number (Switch1, Switch_2, ...) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuse Box|Minigame")
	FString SwitchNamePrefix = TEXT("Switch");

	/** Switch numbers in the order they must go up, e.g. 3, 1, 4, 2. Empty = every switch, lowest number first. Others are decoys */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TArray<int32> SolutionOrder;

	/** Up = the editor rotation turned this far around SwitchFlipAxis (the switch's own axis). Negative = the other way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (Units = "deg"))
	float SwitchFlipAngle = 40.0f;

	/** Local axis a switch turns around (Y = pitch, the usual breaker lever) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	FVector SwitchFlipAxis = FVector(0.0f, 1.0f, 0.0f);

	/** Seconds for a switch to flip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0.02, Units = "s"))
	float SwitchFlipTime = 0.12f;

	/** A switch counts as aimed at when its centre is within this angle of the screen centre (the closest one wins) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0.5, ClampMax = 45, Units = "deg"))
	float SwitchAimTolerance = 6.0f;

	/** How far the mouse can turn the minigame camera from its rest pose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float MinigameYawLimit = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float MinigamePitchLimit = 15.0f;

	/** Seconds for MinigameLight to fade in (the eye adapts with it instead of a white flash after the dark) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float MinigameLightFadeTime = 1.0f;

	/** Camera blend into / out of the minigame */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float EnterBlendTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float ExitBlendTime = 0.5f;

	/** Noise of a wrong switch (AI hearing, tag "FuseBox"). 1 = heard at a listener's full hearing range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, ClampMax = 1))
	float MistakeNoiseLoudness = 0.7f;

	/** Noise of every switch flip (0 = silent for AI) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, ClampMax = 1))
	float SwitchNoiseLoudness = 0.0f;

	/** Fear added by a wrong switch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, ClampMax = 1))
	float FearOnMistake = 0.1f;

	/** A wrong switch sparks: MinigameLight flashes this many times brighter for a moment... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 1))
	float MistakeFlashScale = 4.0f;

	/** ...then flickers for the rest of this time (seconds). 0 = no flash */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float MistakeFlashTime = 0.5f;

	/** Camera jolt on a wrong switch (through the shake intensity setting). Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TSubclassOf<UCameraShakeBase> MistakeShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0))
	float MistakeShakeScale = 0.25f;

	/** After a wrong switch: seconds until every switch snaps back down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float MistakeResetDelay = 0.4f;

	/** After a wrong switch: seconds before the player can flip again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float MistakeLockTime = 1.0f;

	/** Solved: seconds until the power comes back, then until the view returns to the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float SolvedRestoreDelay = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame", meta = (ClampMin = 0, Units = "s"))
	float SolvedExitDelay = 1.5f;

	/** A new outage (Trip Power) knocks the switches down, so the order must be set again. False = once solved, E just restores */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	bool bRepeatMinigameAfterOutage = true;

	/** Show MinigameHintText (HUD control hint, bottom of the screen) while at the box */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	bool bShowMinigameHint = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	FText MinigameHintText;

	/** Played at a switch when it flips */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TObjectPtr<USoundBase> SwitchFlipSound;

	/** Played at the box on a wrong switch (spark, buzz) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TObjectPtr<USoundBase> MistakeSound;

	/** Played when the switches snap back down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TObjectPtr<USoundBase> SwitchResetSound;

	/** Played at the box when the last switch of the order goes up (before PowerUpSound) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuse Box|Minigame")
	TObjectPtr<USoundBase> SolvedSound;

	/** True once the order was found. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Fuse Box|Minigame")
	bool bMinigameSolved = false;

	/** A fuse went in for this outage: leaving the minigame doesn't need a second one. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Fuse Box|Minigame")
	bool bFuseInserted = false;

	/** The player is at the box now. Hide a HUD element, start a hum, ... */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Minigame Started"))
	void BP_OnMinigameStarted(APlayerController* InteractingController);

	/** The player stepped back (bWasSolved: because the order was found) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Minigame Ended"))
	void BP_OnMinigameEnded(bool bWasSolved);

	/** A switch started moving up (bFlippedUp) or down. Not fired for instant resets */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Switch Flipped"))
	void BP_OnSwitchFlipped(int32 SwitchNumber, bool bFlippedUp);

	/** The aimed switch changed (0 = none) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Switch Aimed"))
	void BP_OnSwitchAimed(int32 SwitchNumber);

	/** Wrong switch: sparks, a light flicker, ... (the noise, sound and reset are done in C++) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Minigame Mistake"))
	void BP_OnMinigameMistake(int32 SwitchNumber);

	/** The last switch of the order went up (the power follows after SolvedRestoreDelay) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Fuse Box|Minigame", meta = (DisplayName = "Minigame Solved"))
	void BP_OnMinigameSolved();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// AInteractiveObject
	virtual void PerformInteract(APlayerController* InteractingController) override;

private:

	/** Pushes bPowered to the power subsystem */
	void ApplyPowerState(bool bInstant);

	void PlayPowerSound(USoundBase* Sound) const;

	/** Event.Power.Lost / Restored with the circuits + InteractableTag as context */
	void ReportPowerEvent(const FGameplayTag& EventTag, AActor* InstigatorActor) const;

	/** Lid rotation at Alpha (0 closed, 1 open) */
	void ApplyLidAlpha(float Alpha);

	/** Closed relative rotation of the lid, cached before play */
	FQuat LidClosedRotation = FQuat::Identity;

	/** 0 closed .. 1 open, moves towards bLidOpen */
	float LidAlpha = 0.0f;

	/** Finds the switch components (sorted by number) and caches their down rotation */
	void GatherSwitches();

	/** Index into Switches of this number, or INDEX_NONE */
	int32 FindSwitchIndex(int32 SwitchNumber) const;

	/** Number of the switch that must go up next (0 = order complete) */
	int32 GetNextSolutionNumber() const;

	/** The order to solve: SolutionOrder, or every switch by number */
	void GetSolution(TArray<int32>& OutOrder) const;

	void SetSwitchUp(int32 Index, bool bUp, bool bInstant, bool bPlaySound);
	void ApplySwitchAlpha(const FFuseBoxSwitch& Switch) const;

	/** Lid swing step; true while it still moves */
	bool TickLid(float DeltaSeconds);

	/** Switch flip step; true while any still moves */
	bool TickSwitches(float DeltaSeconds);

	/** Look clamp, camera, aimed switch, light fade, interruptions */
	void TickMinigame(float DeltaSeconds);

	/** Ticks only while the lid or a switch moves, or the minigame runs */
	void UpdateTickEnabled();

	void SetAimedSwitch(int32 Index);

	/** Switch poses from the saved / start state: up when solved or powered, else down */
	void ApplySwitchPoses();

	void HandleMistake(int32 Index);
	void UnlockInput();
	void FinishMistake();
	void HandleSolved();
	void FinishSolvedRestore();
	void FinishSolvedExit();

	/** End of the exit blend: the body is back, controls on */
	void FinishExit();

	/** Shows / hides the pawn and its attached actors (held items); restores only what it hid */
	void SetPlayerHidden(APawn* PlayerPawn, bool bHide);

	TArray<FFuseBoxSwitch> Switches;

	/** MinigameLight's intensity from the Blueprint (the fade goes 0 -> this) */
	float MinigameLightIntensity = 0.0f;

	/** 0..1 fade of MinigameLight while at the box */
	float MinigameLightAlpha = 0.0f;

	/** Seconds since the last mistake's spark; < 0 = none running */
	float MistakeFlashElapsed = -1.0f;

	/** Current flicker step's light multiplier and the time it lasts until */
	float MistakeFlickerScale = 1.0f;
	float MistakeFlickerUntil = 0.0f;

	/** MinigameLight's intensity from the fade and the mistake spark */
	void ApplyMinigameLight();

	/** Closed relative rotation of the minigame camera */
	FQuat CameraRestRotation = FQuat::Identity;

	/** Control rotation = the camera's rest view while at the box (look input moves it, clamped each tick) */
	FRotator LookBase = FRotator::ZeroRotator;

	/** The player's view before the minigame, given back on exit */
	FRotator SavedControlRotation = FRotator::ZeroRotator;

	TWeakObjectPtr<APlayerController> MinigamePlayer;
	TWeakObjectPtr<APawn> MinigamePawn;
	TArray<TWeakObjectPtr<AActor>> HiddenActors;

	FTimerHandle MistakeTimer;
	FTimerHandle UnlockTimer;
	FTimerHandle SolvedTimer;
	FTimerHandle ExitTimer;

	/** Index into Switches of the aimed one, or INDEX_NONE */
	int32 AimedIndex = INDEX_NONE;

	/** Switches of the order that are up */
	int32 SolvedSteps = 0;

	bool bMinigameActive = false;

	/** The view is blending back; the body and controls return when it ends */
	bool bExitPending = false;

	/** A wrong switch is being punished: no flipping */
	bool bInputLocked = false;

	/** The reset after a wrong switch hasn't happened yet */
	bool bMistakePending = false;
};

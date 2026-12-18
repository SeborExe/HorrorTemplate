// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HorrorPhoneTypes.h"
#include "SaveKitSaveable.h"
#include "HorrorPhoneComponent.generated.h"

class AHorrorPhone;
class AHorrorPhoneCharger;
class AHorrorPlayerPawn;
class AItemBase;
class UHorrorPhoneApp;
class UHorrorPhoneWidget;
class UInteractionComponent;
class UInventoryComponent;
class USkeletalMeshComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorPhoneModeChangedSignature, EHorrorPhoneMode, Mode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorPhoneBatteryDeadSignature, bool, bDead);

/**
 *  The player's phone. Lives on the player controller ("Phone"), spawns the phone actor (AHorrorPhone, class from
 *  Project Settings -> Horror Template -> Phone Class) and keeps it attached to the first person camera.
 *
 *  TAB (the pawn's Phone Action):
 *   - Stowed -> Using: the phone comes up in front of the face, the screen UI takes the input (look locked,
 *     slow walk, no sprint, no interaction). Arrows / wheel = Navigate, LMB / E = Select, RMB / Esc = Back.
 *   - Using -> Torch when the LED is on (held low as a flashlight, normal controls; RMB toggles the LED),
 *     else -> Stowed.  Torch -> Using.
 *   - Holding TAB (HoldToStowTime) with the phone out: the LED goes off and the phone goes away at once.
 *  The raise / lower / pose changes are procedural: the phone's transform relative to the camera blends between
 *  StowedPose, UsePose and TorchPose; the right hand follows with IK (UHorrorPlayerAnimInstance reads the phone's
 *  Grip through GetHandTarget). While the phone is out the right hand's item (or a two handed item) is hidden and its light switched off;
 *  both come back when the phone is put away.
 *  The phone goes away by itself (LED off) in a hiding spot, while inspecting / reading, in the journal, in a
 *  conversation, during a scripted scene (move input ignored / interaction blocked) and at Game Over.
 *  Call mode (UHorrorPhoneCallComponent): the phone at the ear (CallPose) while the call's dialogue runs; it only goes
 *  away with the call, a lost pawn or Game Over.
 *
 *  Battery: drained by the LED, the screen (Screen Battery Drain while the UI is up or in a call), the camera's Night mode
 *  and flash. At 0 the phone is dead: the screen goes black (Battery Empty panel for Dead Screen Time when it is up),
 *  no apps, no LED, no calls (they wait, UHorrorPhoneCallComponent), no messages (UHorrorMessagesComponent waits).
 *  It wakes up again at Min Boot Battery: on a charger (AHorrorPhoneCharger, the phone is off the player meanwhile)
 *  or from Set Battery Level. Low Battery Warnings: a sound + the screen's popup, the screen dims while low.
 *  Clock: runs from Project Settings -> Horror Template -> Phone|Clock (start time, speed, 24 h), Set / Advance Phone
 *  Time for time skips; messages, calls and photos take their time from it.
 *  Saving (SaveKit, with the controller's "Player" record): the battery, whether the player has the phone and the clock.
 *  The poses are wishes: each frame the held pose is fitted to the arm (UpdateHeldPose). A phone the wrist can't reach
 *  comfortably (MaxReach) slides towards the camera, and the phone tilts about the wrist so the hand bends at most
 *  MaxWristBend from the forearm (the forearm is worked out like the Two Bone IK will place it, with ElbowTargetOffset).
 *  The component ticks after the controller and before the pawn's skeletal meshes (tick prerequisites), so the
 *  animation reads this frame's pose and view.
 *  Debug: console "Horror.Phone.Debug 1" draws the hand target (Grip) and the hand_r bone axes and prints their distance.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorPhoneComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UHorrorPhoneComponent();

	// ---------- input (called by AHorrorPlayerPawn)

	/** TAB down: raises a stowed phone at once; otherwise starts timing a hold */
	void PhonePressed();

	/** TAB up: Using -> Torch / Stowed, Torch -> Using (not after a hold or a press that raised the phone) */
	void PhoneReleased();

	/** Arrows / wheel (X = right, Y = up). Acts once per new direction */
	void Navigate(const FVector2D& Value);

	/** Navigation keys released */
	void NavigateReleased();

	/** LMB / E while the UI is open */
	void Select();

	/** RMB / Esc while the UI is open: the app's back, else closes the app, else leaves the phone (like TAB) */
	void Back();

	// ---------- state

	UFUNCTION(BlueprintPure, Category="Phone")
	EHorrorPhoneMode GetMode() const { return Mode; }

	/** The screen UI has the input (Using) */
	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsUIOpen() const { return Mode == EHorrorPhoneMode::Using; }

	/** UI open in an app with Free Look (the Camera): mouse look turns the player */
	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsLookFree() const;

	/** Look speed multiplier from the open app (1 without Free Look) */
	float GetLookScale() const;

	/** 0 .. 1: how far the phone has come to the Read Pose (close up apps) */
	float GetCloseUpAlpha() const { return ReadAlpha; }

	/** The phone is in the hand or still on its way into the pocket */
	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsPhoneOut() const { return Mode != EHorrorPhoneMode::Stowed || RaiseAlpha > 0.0f; }

	/** Held as a flashlight */
	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsTorch() const { return Mode == EHorrorPhoneMode::Torch; }

	/** Held at the ear for a phone call */
	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsInCallMode() const { return Mode == EHorrorPhoneMode::Call; }

	/** 0..1 weight of the right hand IK (follows the raise) */
	float GetHandIKAlpha() const;

	/**
	 *  Where hand_r goes this frame (world), placed from the camera's location and the pawn's view rotation (the camera
	 *  only turns to the view after the animation update, so its own rotation is a frame old).
	 *  With the Hand Socket on the arms: the hand transform that puts the socket (and the phone on it) on the held pose,
	 *  bOutExactRotation = true. Without it: the phone's Grip, the hand's rotation comes from the phone's finger / palm
	 *  directions (bOutExactRotation = false). OutElbowTarget = the Two Bone IK joint target (ElbowTargetOffset).
	 *  False while the phone is away
	 */
	bool GetHandTarget(FTransform& OutHand, FVector& OutElbowTarget, bool& bOutExactRotation) const;

	/** Walking speed multiplier while the UI is open */
	float GetUseMoveScale() const { return UseMoveScale; }

	/** The phone actor (null until the first pawn with a camera) */
	UFUNCTION(BlueprintPure, Category="Phone")
	AHorrorPhone* GetPhone() const { return Phone; }

	/** The open app, or null on the home screen */
	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneApp* GetOpenApp() const;

	/** The apps shown on the home screen, in order */
	UFUNCTION(BlueprintPure, Category="Phone")
	TArray<UHorrorPhoneApp*> GetVisibleApps() const;

	/** An app by its App Id (also hidden ones), or null */
	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneApp* FindApp(FName AppId) const;

	// ---------- scripting

	/** Takes the phone out with the UI open. False when the phone can't be used now */
	UFUNCTION(BlueprintCallable, Category="Phone")
	bool RaisePhone();

	/** Puts the phone away (LED off) */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void StowPhone();

	/** Opens an app by its App Id (raises the phone first). False when there is no such visible app */
	UFUNCTION(BlueprintCallable, Category="Phone")
	bool OpenApp(FName AppId);

	/** Closes the open app (back to the home screen) */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void CloseApp();

	UFUNCTION(BlueprintCallable, Category="Phone")
	void SetFlashlightOn(bool bOn);

	UFUNCTION(BlueprintCallable, Category="Phone")
	void ToggleFlashlight();

	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsFlashlightOn() const;

	/** Without the phone TAB does nothing (e.g. the phone is found later in the story). Saved */
	UFUNCTION(BlueprintCallable, Category="Phone")
	void SetPhoneAvailable(bool bAvailable);

	UFUNCTION(BlueprintPure, Category="Phone")
	bool IsPhoneAvailable() const { return bPhoneAvailable; }

	/**
	 *  "23:05" (24 h, also "7:05") sets the running clock like Set Phone Time. Any other text is shown instead of the
	 *  time (e.g. "??:??") until Set Phone Time or an empty text; the clock keeps running underneath. Saved
	 */
	UFUNCTION(BlueprintCallable, Category="Phone|Clock")
	void SetClockText(FText NewTime);

	/** The time on the screen, e.g. 23:47 (what messages, calls and photos are stamped with) */
	UFUNCTION(BlueprintPure, Category="Phone|Clock")
	FText GetClockText() const { return ClockText; }

	/** Sets the clock (24 h). It keeps running from there. Saved */
	UFUNCTION(BlueprintCallable, Category="Phone|Clock")
	void SetPhoneTime(int32 Hour, int32 Minute);

	/** Moves the clock on by Minutes (a time skip; negative goes back), past midnight too */
	UFUNCTION(BlueprintCallable, Category="Phone|Clock")
	void AdvancePhoneTime(float Minutes);

	/** Stops / starts the clock (Phone Clock Speed in Project Settings sets how fast it runs). Saved */
	UFUNCTION(BlueprintCallable, Category="Phone|Clock")
	void SetClockRunning(bool bRunning);

	UFUNCTION(BlueprintPure, Category="Phone|Clock")
	bool IsClockRunning() const { return bClockRunning; }

	/** The clock's time (24 h) */
	UFUNCTION(BlueprintPure, Category="Phone|Clock")
	void GetPhoneTime(int32& OutHour, int32& OutMinute) const;

	/** Battery 0-100 */
	UFUNCTION(BlueprintPure, Category="Phone|Battery")
	float GetBatteryLevel() const { return BatteryLevel; }

	/** Sets the battery (0-100). A dead phone wakes up at Min Boot Battery */
	UFUNCTION(BlueprintCallable, Category="Phone|Battery")
	void SetBatteryLevel(float NewLevel);

	/** The battery ran out: black screen, no apps / LED / calls / messages until it is charged to Min Boot Battery */
	UFUNCTION(BlueprintPure, Category="Phone|Battery")
	bool IsBatteryDead() const { return bBatteryDead; }

	/** Calls can ring now: the player has the phone, it isn't dead and isn't on a charger (else they wait) */
	UFUNCTION(BlueprintPure, Category="Phone|Battery")
	bool CanReceiveCalls() const;

	/** The phone lies on a charger (not in the player's pocket) */
	UFUNCTION(BlueprintPure, Category="Phone|Battery")
	bool IsOnCharger() const;

	/** The charger holding the phone, or null */
	UFUNCTION(BlueprintPure, Category="Phone|Battery")
	AHorrorPhoneCharger* GetCharger() const;

	/** Puts the phone on NewCharger (called by the charger): it goes away (bInstant = at once, a load). False in a call / without the phone */
	bool PlaceOnCharger(AHorrorPhoneCharger* NewCharger, bool bInstant);

	/** The player takes the phone back from the charger (called by the charger) */
	void TakeFromCharger();

	/** Rebuilds the home screen (an app was shown / hidden) */
	void RefreshHomeScreen();

	/**
	 *  A phone call was answered (UHorrorPhoneCallComponent): the app closes, the LED goes off and the phone goes to the
	 *  ear (Call Pose), from the pocket too. False when the phone can't be used (no phone, no pawn, game over)
	 */
	bool BeginCallHold();

	/** The call ended: the phone goes back to the pocket */
	void EndCallHold();

	/** The phone buzzes in the hand (an incoming call) */
	void SetVibrating(bool bNewVibrating) { bVibrating = bNewVibrating; }

	/** Stowed / Using / Torch changed */
	UPROPERTY(BlueprintAssignable, Category="Phone")
	FHorrorPhoneModeChangedSignature OnModeChanged;

	/** The battery ran out (true) / the phone woke up again after charging (false), e.g. a "find a charger" objective */
	UPROPERTY(BlueprintAssignable, Category="Phone|Battery")
	FHorrorPhoneBatteryDeadSignature OnBatteryDeadChanged;

	// ISaveKitSaveable
	virtual void OnPreSave_Implementation() override;
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** Phone actor class. Empty = Project Settings -> Horror Template -> Phone Class */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone")
	TSubclassOf<AHorrorPhone> PhoneClass;

	/** Home screen apps in order. Empty = a Flashlight app is added on BeginPlay */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category="Phone")
	TArray<TObjectPtr<UHorrorPhoneApp>> Apps;

	/** Icons per row on the home screen (Up / Down move by a row) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone", meta = (ClampMin = 1, ClampMax = 6))
	int32 HomeColumns = 3;

	/** Phone transform relative to the camera while the UI is open (X forward, Y right, Z up). Keep it within the arm's reach */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses")
	FTransform UsePose = FTransform(FRotator(-8.0, 0.0, 0.0), FVector(34.0, 2.0, -8.0));

	/** Phone transform relative to the camera when held as a flashlight (the LED on the back points forward). Within reach too */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses")
	FTransform TorchPose = FTransform(FRotator(-4.0, -6.0, 0.0), FVector(32.0, 12.0, -15.0));

	/**
	 *  Phone transform relative to the camera while an app with Close Up (e.g. Messages) is open: close to the eyes,
	 *  a little below the middle and to the right, so the screen fills much of the view (small text can be read) while the
	 *  thumb and fingers holding it stay visible
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses")
	FTransform ReadPose = FTransform(FRotator(-8.0, 0.0, 0.0), FVector(20.0, 2.5, -4.5));

	/**
	 *  Phone transform relative to the camera during a call: at the ear, the screen towards the head (mostly out of view).
	 *  Within reach too; tune it with Horror.Phone.Debug 1
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses")
	FTransform CallPose = FTransform(FRotator(0.0, 90.0, 0.0), FVector(8.0, 16.0, -5.0));

	/** How far (cm) the phone shakes while it vibrates in the hand */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses", meta = (ClampMin = 0, Units = "cm"))
	float VibrateAmplitude = 0.25f;

	/** Phone transform relative to the camera when put away (below the view, where it comes from) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses")
	FTransform StowedPose = FTransform(FRotator(40.0, 10.0, -25.0), FVector(18.0, 14.0, -42.0));

	/**
	 *  Socket on the first person arms (on hand_r, added in the Skeleton editor) the phone sits on. While the arms have
	 *  it, the phone rides on it (always in the hand) and the hand is moved so the phone lands on the held pose. Without
	 *  it the phone follows the camera and hand_r goes to the phone's Grip
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand")
	FName HandSocket = TEXT("PhoneSocket");

	/** Where the elbow points while holding the phone (Two Bone IK joint target), relative to the camera: X forward, Y right, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand")
	FVector ElbowTargetOffset = FVector(0.0, 35.0, -45.0);

	/** How far the wrist may be from the shoulder, as a part of the arm's length (a straight arm bends the wrist). Further away, the phone slides towards the camera. 1 = off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand", meta = (ClampMin = 0.5, ClampMax = 1))
	float MaxReach = 0.88f;

	/** How close to the camera the phone may slide for MaxReach, as a part of its pose distance */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand", meta = (ClampMin = 0.3, ClampMax = 1))
	float MinPullRatio = 0.7f;

	/** The most the hand may bend from the forearm; beyond it the phone tilts with the hand (about the wrist). 180 = off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Hand", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float MaxWristBend = 30.0f;

	/** Seconds to take the phone out / put it away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses", meta = (ClampMin = 0.05, Units = "s"))
	float RaiseTime = 0.35f;

	/** Seconds to move between the UI pose and the flashlight pose */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses", meta = (ClampMin = 0.05, Units = "s"))
	float PoseChangeTime = 0.3f;

	/** Slight hand drift while held (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Poses", meta = (ClampMin = 0, Units = "cm"))
	float IdleSway = 0.15f;

	/** Holding TAB this long puts the phone away at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone", meta = (ClampMin = 0.1, Units = "s"))
	float HoldToStowTime = 0.4f;

	/** Walking speed multiplier while the UI is open (no sprint) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone", meta = (ClampMin = 0, ClampMax = 1))
	float UseMoveScale = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> RaiseSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> StowSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> NavigateSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> SelectSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> BackSound;

	/** One vibration burst, played at the start of every 0.4 s buzz while the phone vibrates (incoming call) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> BuzzSound;

	/** The battery fell below one of the Low Battery Warnings */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> LowBatterySound;

	/** The battery ran out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Sounds")
	TObjectPtr<USoundBase> ShutdownSound;

	/** Battery percent per second while the screen is in use (UI up or in a call), on top of the LED. 0.05 = 33 min of screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Battery", meta = (ClampMin = 0))
	float ScreenBatteryDrain = 0.05f;

	/** A dead phone switches on again once charged to this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Battery", meta = (ClampMin = 0.1, ClampMax = 100))
	float MinBootBattery = 2.0f;

	/** How long a dead phone shows the Battery Empty panel when it dies in the hand or is taken out, before the screen goes black */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Battery", meta = (ClampMin = 0, Units = "s"))
	float DeadScreenTime = 1.5f;

	/** Battery levels that warn once on the way down (sound + the screen's Low Battery popup) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Battery")
	TArray<float> LowBatteryWarnings;

	/** How long the Low Battery popup stays on the screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone|Battery", meta = (ClampMin = 0.5, Units = "s"))
	float LowBatteryPopupTime = 3.0f;

	/** The player has a phone. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Phone")
	bool bPhoneAvailable = true;

	/** Battery 0-100. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Phone", meta = (ClampMin = 0, ClampMax = 100))
	float BatteryLevel = 100.0f;

	/** Time on the screen (from ClockMinutes, or the Clock Override) */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone|Clock")
	FText ClockText;

	/** The clock: minutes since midnight (0 .. 1440). Starts at Project Settings -> Horror Template -> Phone|Clock. Saved */
	UPROPERTY(SaveGame)
	float ClockMinutes = 0.0f;

	/** The clock runs (Set Clock Running). Saved */
	UPROPERTY(SaveGame)
	bool bClockRunning = true;

	/** Shown instead of the time while set (Set Clock Text with a text that isn't a time). Saved */
	UPROPERTY(SaveGame)
	FText ClockOverride;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** The spawned phone actor */
	UPROPERTY(Transient)
	TObjectPtr<AHorrorPhone> Phone;

	EHorrorPhoneMode Mode = EHorrorPhoneMode::Stowed;

	/** 0 = in the pocket .. 1 = in the hand */
	float RaiseAlpha = 0.0f;

	/** 0 = UI pose .. 1 = flashlight pose */
	float TorchAlpha = 0.0f;

	/** 0 = UI pose .. 1 = close up (ReadPose), while the open app asks for it */
	float ReadAlpha = 0.0f;

	/** 0 = UI / flashlight pose .. 1 = at the ear (CallPose) */
	float CallAlpha = 0.0f;

	/** Buzzing (an incoming call) */
	bool bVibrating = false;

	/** Whole second of world time whose buzz already played its BuzzSound */
	int64 LastBuzzSecond = -1;

	/** What the apps' badges added up to when the widget was last told (BadgesChanged) */
	int32 WidgetBadgeSum = -1;

	/** Index into Apps of the open app */
	int32 OpenAppIndex = INDEX_NONE;

	/** Highlighted entry of the home screen (index into GetVisibleApps) */
	int32 SelectedIndex = 0;

	/** World time TAB went down, < 0 when not held */
	double PressTime = -1.0;

	/** The current TAB press already did its job (raised the phone / held to stow) */
	bool bPressConsumed = false;

	/** Last navigation direction (one step per new direction) */
	FIntPoint LastNavDirection = FIntPoint::ZeroValue;

	/** The hand item hidden while the phone is out, and whether its light was on */
	TWeakObjectPtr<AItemBase> HiddenHandItem;
	bool bRestoreHandLight = false;

	/** Interaction blocked while the UI is open */
	TWeakObjectPtr<UInteractionComponent> BlockedInteraction;

	/** The screen widget already filled, and what it was last told */
	TWeakObjectPtr<UHorrorPhoneWidget> BoundWidget;
	bool bWidgetLightOn = false;
	int32 WidgetBatteryPercent = -1;
	bool bWidgetBatteryLow = false;

	/** The phone's pose relative to the camera this frame, fitted to the arm (UpdateHeldPose) */
	FTransform HeldPose = FTransform::Identity;
	bool bHeldPoseValid = false;

	/** hand_r relative to the phone actor (from the Hand Socket, else the Grip), and the hand's finger direction in it */
	FTransform HandInPhone = FTransform::Identity;
	FVector HandFingerInPhone = FVector::ZeroVector;
	bool bHandFromSocket = false;

	/** What UpdateHeldPose found (Horror.Phone.Debug) */
	FVector DebugShoulder = FVector::ZeroVector;
	float DebugArmLength = 0.0f;
	float DebugReach = 0.0f;
	float DebugPull = 1.0f;
	float DebugWristBend = 0.0f;

	/** The pawn's skeletal meshes made to tick after this component */
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> OrderedMeshes;

	/** Shown the "no Phone Class" error once */
	bool bReportedMissingClass = false;

	/** The battery ran out and the phone hasn't been charged to Min Boot Battery yet */
	bool bBatteryDead = false;

	/** Seconds the Battery Empty panel stays up before the screen goes black (0 = not showing) */
	float DeadScreenTimeLeft = 0.0f;

	/** The battery last tick (Low Battery Warnings fire on the way down past a level) */
	float LastWarningBattery = 100.0f;

	/** Seconds the Low Battery popup stays up, and the level it shows */
	float LowBatteryPopupLeft = 0.0f;
	int32 LowBatteryPopupPercent = 0;

	/** The charger holding the phone */
	TWeakObjectPtr<AHorrorPhoneCharger> CurrentCharger;

	/** The clock's minute on the screen now (-1 = not shown yet) */
	int32 ShownClockMinute = -1;

	/** A save put its clock in (BeginPlay then leaves the start time alone) */
	bool bClockFromSave = false;

	/** Runs the clock, updates the text when the minute changes */
	void UpdateClock(float DeltaTime);

	/** ClockText from ClockMinutes / the override; tells the widget when it changed (bForce: always) */
	void UpdateClockText(bool bForce);

	/** Charges the phone on a powered charger (also without a pawn) */
	void UpdateCharging(float DeltaTime);

	/** Adds Delta (percent) to the battery, on the phone actor too */
	void ChangeBattery(float Delta);

	/** Screen drain, dead / alive, the dead screen, low battery warnings and dimming (phone actor present) */
	void UpdatePower(float DeltaTime);

	/** The battery ran out / the phone wakes up */
	void EnterDeadState();
	void LeaveDeadState();

	/** The screen comes on with the Battery Empty panel for Dead Screen Time, then goes black */
	void ShowDeadScreen();

	AHorrorPlayerPawn* GetPlayerPawn() const;
	UInventoryComponent* GetInventory() const;

	/** Spawns the phone and keeps it on the current pawn's camera. False when there is no phone / camera */
	bool EnsurePhone();

	/** Whether the phone may be (or stay) out now */
	bool CanUsePhone() const;

	void SetMode(EHorrorPhoneMode NewMode);

	/** Stowed at once, no animation (load, pawn change) */
	void SnapStowed();

	/** Phone transform relative to the camera now (raise / flashlight blend and sway), before fitting it to the arm */
	FTransform GetCurrentPose() const;

	/** The camera with this frame's view rotation. False without a pawn / camera */
	bool GetViewTransform(FTransform& OutView) const;

	/** The Grip relative to the phone actor */
	FTransform GetGripInPhone() const;

	/** HandInPhone / HandFingerInPhone / bHandFromSocket from the arms' Hand Socket (else the Grip) */
	void UpdateHandInPhone(const USkeletalMeshComponent* ArmsMesh);

	/** Attaches the phone to Parent (at Socket) unless it is there already */
	void AttachPhone(USceneComponent* Parent, FName Socket);

	/** Fits DesiredPose (relative to the camera) to the right arm: reach, then wrist bend */
	FTransform FitPoseToArm(const FTransform& DesiredPose);

	/** HeldPose from the current pose, onto the phone actor */
	void UpdatePhoneTransform();

	/** The pawn's skeletal meshes (animation) tick after this component and the controller. Null = only undo */
	void OrderPawnMeshes(AHorrorPlayerPawn* Pawn);

	/** Hides the right hand's item while the phone is out (checked every frame: equips change) */
	void UpdateHandItem();

	/** Shows the hidden hand item again (phone fully away) */
	void RestoreHandItem();

	void SetInteractionBlock(bool bBlock);

	void OpenAppAt(int32 AppIndex);

	/** Tells the widget everything (first bind) / what changed (every frame) */
	void PushAllToWidget();
	void UpdateWidget();

	/** All apps' badge counts, weighted by position (a change = BadgesChanged) */
	int32 GetBadgeSum() const;
	UHorrorPhoneWidget* GetWidget() const;

	void PlayPhoneSound(USoundBase* Sound) const;

	void DrawDebug() const;
};

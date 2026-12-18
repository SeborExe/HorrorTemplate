// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HorrorSettings.generated.h"

class AHorrorPhone;
class APlayerController;
class UHorrorDialogueWidget;
class UMaterialParameterCollection;
class USoundBase;
class USoundClass;
class USoundMix;
class UWorld;

/**
 *  The player's options (menu Settings). Graphics quality, resolution, window mode, VSync and the frame limit
 *  are not here: they are the engine's UGameUserSettings (Blueprint: Get Game User Settings).
 */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorSettingsData
{
	GENERATED_BODY()

	// --- controls and camera

	/** Look speed multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls", meta = (ClampMin = 0.1, ClampMax = 3))
	float MouseSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls")
	bool bInvertY = false;

	/** Crouch key toggles instead of being held */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Controls")
	bool bToggleCrouch = false;

	/** Camera field of view (the arms keep their own) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = 60, ClampMax = 120, Units = "deg"))
	float FieldOfView = 90.0f;

	/** Strength of every camera shake (0 = none) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = 0, ClampMax = 1))
	float CameraShake = 1.0f;

	/** Head bob while walking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	bool bHeadBob = true;

	// --- audio and subtitles

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = 0, ClampMax = 1))
	float MasterVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = 0, ClampMax = 1))
	float MusicVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = 0, ClampMax = 1))
	float EffectsVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio", meta = (ClampMin = 0, ClampMax = 1))
	float VoiceVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Subtitles")
	bool bSubtitles = true;

	/** Subtitle text size (the HUD scales its font) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Subtitles", meta = (ClampMin = 0.5, ClampMax = 2))
	float SubtitleScale = 1.0f;

	// --- picture

	/** 1 = normal; higher = brighter (display gamma 2.2 × this) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Picture", meta = (ClampMin = 0.5, ClampMax = 1.5))
	float Brightness = 1.0f;

	/** Strength of the VHS filter (0 = clean picture) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Picture", meta = (ClampMin = 0, ClampMax = 1))
	float VhsStrength = 1.0f;

	/**
	 *  Clamps every value into its allowed range (the ClampMin / ClampMax above only limit the editor and
	 *  Blueprint pins, not a struct built in a graph). Not finite -> default. Returns true when something changed
	 */
	bool Sanitize();
};

/**
 *  Project Settings → Game → Horror Template: maps for the menus and the assets the options drive.
 *  Stored in Config/DefaultGame.ini.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Horror Template"))
class HORRORTEMPLATE_API UHorrorProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UHorrorProjectSettings* Get() { return GetDefault<UHorrorProjectSettings>(); }

	/** The main menu map (Return To Main Menu) */
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** The first map of a new game */
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> NewGameMap;

	/**
	 *  SaveKit slot of the playthrough (one playthrough: New Game clears every save). Same as the player
	 *  controller's Default Save Slot, used when a level is played directly
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Save")
	FString GameSlot = TEXT("Slot_0");

	/** The sound mix the volume options are applied through (pushed once per world) */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundMix> SettingsSoundMix;

	/** Parent of every sound class (Master Volume) */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> MasterSoundClass;

	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> MusicSoundClass;

	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> EffectsSoundClass;

	/** Monologue / dialogue voices */
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	TSoftObjectPtr<USoundClass> VoiceSoundClass;

	/** MPC_Horror: the VHS filter reads its strength from it */
	UPROPERTY(Config, EditAnywhere, Category = "Picture")
	TSoftObjectPtr<UMaterialParameterCollection> HorrorParameters;

	/** Scalar parameter in HorrorParameters for the VHS strength (0..1) */
	UPROPERTY(Config, EditAnywhere, Category = "Picture")
	FName VhsStrengthParameter = TEXT("VhsStrength");

	// ---------- game flow

	/** Seconds the screen and sound fade to black before New Game / Continue / Main Menu open their map. 0 = hard cut */
	UPROPERTY(Config, EditAnywhere, Category = "Game Flow", meta = (ClampMin = 0, Units = "s"))
	float LevelFadeOutTime = 0.5f;

	/** Seconds a level (game or main menu) fades in from black when it starts - also after a load or a game over. 0 = no fade */
	UPROPERTY(Config, EditAnywhere, Category = "Game Flow", meta = (ClampMin = 0, Units = "s"))
	float LevelFadeInTime = 1.0f;

	// ---------- UI fades (HorrorUIFade.h)

	/** HUD elements, menus, phone pages and the dialogue fade instead of popping. Off = instant, as before */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (DisplayName = "Enable UI Fades"))
	bool bUIFades = true;

	/** Seconds a HUD element (subtitle, prompt, banners, toast...) fades in when shown. Per element in the HUD's Faded Widgets */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float UIShowTime = 0.15f;

	/** Seconds a HUD element fades out when hidden */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float UIHideTime = 0.25f;

	/** Seconds a menu screen (main menu, pause, settings, confirm) fades in / out */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float MenuFadeTime = 0.2f;

	/** Seconds the phone screen takes to settle on a new page (app opened / closed, chat, photo, journal entry) */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float PhonePageFadeTime = 0.12f;

	/** Screen opacity a new phone page starts from (0 = from black, 1 = no fade) */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, ClampMax = 1))
	float PhonePageStartOpacity = 0.3f;

	/** Seconds the dialogue view fades in when a conversation starts */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float DialogueFadeInTime = 0.25f;

	/** One blink of the dialogue's "continue" hint (ContinueHint), in seconds. 0 = no blink */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, Units = "s"))
	float ContinueHintBlinkTime = 1.0f;

	/** Lowest opacity of the blinking continue hint */
	UPROPERTY(Config, EditAnywhere, Category = "UI Fades", meta = (ClampMin = 0, ClampMax = 1))
	float ContinueHintMinOpacity = 0.25f;

	// ---------- dialogue

	/** The dialogue view used by Start Conversation (WBP_Dialogue, parent HorrorDialogueWidget) */
	UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
	TSoftClassPtr<UHorrorDialogueWidget> DialogueWidgetClass;

	// ---------- phone

	/** The phone in the player's hand (BP_Phone, parent HorrorPhone). Spawned by the controller's Phone component; empty = no phone */
	UPROPERTY(Config, EditAnywhere, Category = "Phone")
	TSoftClassPtr<AHorrorPhone> PhoneClass;

	/** The phone's clock at the start of a new game (hour, 0-23). It runs from here; a save keeps its time */
	UPROPERTY(Config, EditAnywhere, Category = "Phone|Clock", meta = (ClampMin = 0, ClampMax = 23))
	int32 PhoneClockStartHour = 23;

	/** The phone's clock at the start of a new game (minute) */
	UPROPERTY(Config, EditAnywhere, Category = "Phone|Clock", meta = (ClampMin = 0, ClampMax = 59))
	int32 PhoneClockStartMinute = 40;

	/** Clock minutes per real minute: 1 = real time, 0 = it only changes from scripts (Set / Advance Phone Time) */
	UPROPERTY(Config, EditAnywhere, Category = "Phone|Clock", meta = (ClampMin = 0, ClampMax = 60))
	float PhoneClockSpeed = 1.0f;

	/** 23:47 (on) or 11:47 PM (off) */
	UPROPERTY(Config, EditAnywhere, Category = "Phone|Clock", meta = (DisplayName = "24 Hour Clock"))
	bool bPhoneClock24Hour = true;

	// ---------- threat music (UHorrorThreatMusicSubsystem). Looping sounds, Sound Class = Music

	/** Low tension loop while a stalker near the player checks a noise, searches or looks into a hiding spot */
	UPROPERTY(Config, EditAnywhere, Category = "Threat Music")
	TSoftObjectPtr<USoundBase> TensionMusic;

	/** Chase loop (a stalker can override it: Chase Music on the stalker) */
	UPROPERTY(Config, EditAnywhere, Category = "Threat Music")
	TSoftObjectPtr<USoundBase> ChaseMusic;

	/** One-shot (2D) the moment a chase starts - not again while the chase music still plays */
	UPROPERTY(Config, EditAnywhere, Category = "Threat Music")
	TSoftObjectPtr<USoundBase> ChaseSting;

	/** Tension plays only while the searching stalker is this close to the player */
	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "cm"))
	float TensionRange = 2000.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "s"))
	float TensionFadeIn = 2.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "s"))
	float TensionFadeOut = 3.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "s"))
	float ChaseFadeIn = 0.3f;

	/** The chase music keeps playing this long after the last stalker stopped chasing (lost the player) */
	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "s"))
	float ChaseLingerTime = 4.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Threat Music", meta = (ClampMin = 0, Units = "s"))
	float ChaseFadeOut = 3.0f;

	// ---------- default sounds. A component / actor whose own sound slot is empty takes the sound from here
	// when it begins play (HorrorDefaultSounds::Fill; a sound set in the Blueprint or on the instance always wins).
	// Empty here = silent.

	// phone (UHorrorPhoneComponent, 2D)
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneRaiseSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneStowSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneNavigateSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneSelectSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneBackSound;

	/** One 0.4 s vibration burst, played at the start of every buzz while the phone vibrates (incoming call) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneBuzzSound;

	/** The battery fell below a warning level (Low Battery Warnings on the phone component, 15% / 5%) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneLowBatterySound;

	/** The battery ran out: the phone switches off */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneShutdownSound;

	/** The phone is put on / taken off a charger (AHorrorPhoneCharger, at the charger) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Phone")
	TSoftObjectPtr<USoundBase> PhoneChargerSound;

	// messages (UHorrorMessagesComponent, 2D)
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Messages")
	TSoftObjectPtr<USoundBase> MessageNotificationSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Messages")
	TSoftObjectPtr<USoundBase> MessageReceivedSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Messages")
	TSoftObjectPtr<USoundBase> MessageSentSound;

	// calls (UHorrorPhoneCallComponent, 2D)
	/** One ring (about 2 s), repeated every Ring Interval */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Calls")
	TSoftObjectPtr<USoundBase> CallRingSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Calls")
	TSoftObjectPtr<USoundBase> CallAnswerSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Calls")
	TSoftObjectPtr<USoundBase> CallHangUpSound;

	// camera app (UHorrorPhoneCameraComponent, 2D)
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Camera")
	TSoftObjectPtr<USoundBase> CameraShutterSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Camera")
	TSoftObjectPtr<USoundBase> CameraZoomSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Camera")
	TSoftObjectPtr<USoundBase> CameraModeSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Camera")
	TSoftObjectPtr<USoundBase> CameraErrorSound;

	// power (AFuseBox, ALightSwitch, ULampComponent; 3D at the actor - the sound asset needs an attenuation)
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseLidOpenSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseLidCloseSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> PowerDownSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> PowerUpSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseSwitchFlipSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseMistakeSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseSwitchResetSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> FuseSolvedSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> LightSwitchClickSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> LampFlickerSound;

	/** Looping hum of a lit lamp (follows its brightness, silent without power) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Power")
	TSoftObjectPtr<USoundBase> LampHumSound;

	// items
	/** A light item (flashlight) switched on / off by the player */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Items")
	TSoftObjectPtr<USoundBase> FlashlightOnSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Items")
	TSoftObjectPtr<USoundBase> FlashlightOffSound;

	/** The player picks an item up (2D) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Items")
	TSoftObjectPtr<USoundBase> ItemPickupSound;

	// footsteps (UHeadBobComponent on the player pawn; synthetic stand-ins until recorded steps exist)
	/** Walking steps, one picked at random per step. Used on surfaces without their own sound (Footstep Sounds map) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> FootstepWalkSounds;

	/** Sprinting steps. Empty = the walking ones */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Footsteps")
	TArray<TSoftObjectPtr<USoundBase>> FootstepSprintSounds;

	/** Landing after a jump / fall. Empty = a step */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Footsteps")
	TSoftObjectPtr<USoundBase> FootstepLandingSound;

	// player
	/** Looping heartbeat (UFearComponent) */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Player")
	TSoftObjectPtr<USoundBase> HeartbeatSound;

	// menus (UHorrorMenuWidget: Back on Escape; Play Menu Sound for buttons)
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Menu")
	TSoftObjectPtr<USoundBase> MenuHoverSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Menu")
	TSoftObjectPtr<USoundBase> MenuClickSound;

	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Menu")
	TSoftObjectPtr<USoundBase> MenuBackSound;

	// scares
	/** Stalker catch (AStalkerCharacter Jumpscare Sound) and AJumpscareActor Sound */
	UPROPERTY(Config, EditAnywhere, Category = "Default Sounds|Scares")
	TSoftObjectPtr<USoundBase> JumpscareSound;
};

/** The Default Sounds of Project Settings -> Horror Template */
namespace HorrorDefaultSounds
{
	/** A default sound setting, e.g. &UHorrorProjectSettings::PhoneRaiseSound */
	using FSetting = TSoftObjectPtr<USoundBase> UHorrorProjectSettings::*;

	/** Fills an empty sound slot with the default (loaded now). A slot that is already set is kept */
	HORRORTEMPLATE_API void Fill(TObjectPtr<USoundBase>& Slot, FSetting Default);

	/** A default list of sounds, e.g. &UHorrorProjectSettings::FootstepWalkSounds */
	using FSettingList = TArray<TSoftObjectPtr<USoundBase>> UHorrorProjectSettings::*;

	/** Fills an empty list with the defaults (loaded now; missing ones skipped). A list that has entries is kept */
	HORRORTEMPLATE_API void FillArray(TArray<TObjectPtr<USoundBase>>& Slots, FSettingList Default);

	/** Plays a default sound 2D as a UI sound (also while paused), e.g. the menu sounds */
	HORRORTEMPLATE_API void PlayUI(const UObject* WorldContextObject, FSetting Sound);
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorSettingsChangedSignature, const FHorrorSettingsData&, Settings);

/**
 *  Loads, applies and saves the player's options (FHorrorSettingsData). Saved in the user's
 *  GameUserSettings.ini (Saved/Config, section [HorrorTemplate.Settings]) - not in the project's Config and
 *  not as a SaveKit slot.
 *
 *  Applied to: the possessed AHorrorPlayerPawn (look speed, invert Y, toggle crouch, FOV, head bob), the
 *  camera shake intensity, the monologue subtitles, the HUD ("Settings Changed": subtitle size), the volume
 *  sound classes (through SettingsSoundMix), the display gamma and the VHS strength in MPC_Horror.
 *  The game's controllers call ApplyToPlayer when they start / possess; the menus call SetSettings.
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UHorrorSettingsSubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Settings")
	const FHorrorSettingsData& GetSettings() const { return Settings; }

	/** Takes new options, applies them at once and (bSave) writes them to disk */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void SetSettings(const FHorrorSettingsData& NewSettings, bool bSave = true);

	/** Default options (not saved until Set Settings) */
	UFUNCTION(BlueprintPure, Category = "Settings")
	FHorrorSettingsData GetDefaultSettings() const { return FHorrorSettingsData(); }

	/** Writes the current options to disk */
	UFUNCTION(BlueprintCallable, Category = "Settings")
	void SaveSettings();

	/** Applies everything to this player (their pawn, HUD, monologue) and to the world they are in */
	void ApplyToPlayer(APlayerController* PlayerController);

	/** Applies everything to the local player and the current world */
	UFUNCTION(BlueprintCallable, Category = "Settings", meta = (WorldContext = "WorldContextObject"))
	void ApplyNow(const UObject* WorldContextObject);

	UPROPERTY(BlueprintAssignable, Category = "Settings")
	FHorrorSettingsChangedSignature OnSettingsChanged;

private:

	void LoadSettings();
	void ApplyGlobal();
	void ApplyAudio(UWorld* World);
	void ApplyPicture(UWorld* World);

	FHorrorSettingsData Settings;
};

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

	// ---------- dialogue

	/** The dialogue view used by Start Conversation (WBP_Dialogue, parent HorrorDialogueWidget) */
	UPROPERTY(Config, EditAnywhere, Category = "Dialogue")
	TSoftClassPtr<UHorrorDialogueWidget> DialogueWidgetClass;

	// ---------- phone

	/** The phone in the player's hand (BP_Phone, parent HorrorPhone). Spawned by the controller's Phone component; empty = no phone */
	UPROPERTY(Config, EditAnywhere, Category = "Phone")
	TSoftClassPtr<AHorrorPhone> PhoneClass;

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
};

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

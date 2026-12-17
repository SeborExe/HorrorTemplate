// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "FocusZoomComponent.h"
#include "HeadBobComponent.h"
#include "HorrorCameraLibrary.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"
#include "HorrorPlayerPawn.h"
#include "HorrorTemplate.h"
#include "MonologueComponent.h"

namespace HorrorSettingsPrivate
{
	/** In the user's GameUserSettings.ini (Saved/Config/<platform>/) */
	const TCHAR* Section = TEXT("HorrorTemplate.Settings");
	const TCHAR* Key = TEXT("Settings");
	const TCHAR* VersionKey = TEXT("Version");

	/**
	 *  Saved settings with another version are dropped (defaults used and written back).
	 *  2: first checked version - files without it may hold broken values (all zeros, Dec 10 2026)
	 */
	constexpr int32 SettingsVersion = 2;

	/** The engine's default display gamma; Brightness scales it */
	constexpr float DefaultGamma = 2.2f;

	/** Clamps Value into Min..Max; not finite -> Default. Sets bChanged when the value moved */
	void ClampSetting(float& Value, float Min, float Max, float Default, bool& bChanged)
	{
		const float NewValue = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Default;
		if (NewValue != Value)
		{
			Value = NewValue;
			bChanged = true;
		}
	}
}

bool FHorrorSettingsData::Sanitize()
{
	using HorrorSettingsPrivate::ClampSetting;
	const FHorrorSettingsData Defaults;
	bool bChanged = false;

	ClampSetting(MouseSensitivity, 0.1f, 3.0f, Defaults.MouseSensitivity, bChanged);
	ClampSetting(FieldOfView, 60.0f, 120.0f, Defaults.FieldOfView, bChanged);
	ClampSetting(CameraShake, 0.0f, 1.0f, Defaults.CameraShake, bChanged);
	ClampSetting(MasterVolume, 0.0f, 1.0f, Defaults.MasterVolume, bChanged);
	ClampSetting(MusicVolume, 0.0f, 1.0f, Defaults.MusicVolume, bChanged);
	ClampSetting(EffectsVolume, 0.0f, 1.0f, Defaults.EffectsVolume, bChanged);
	ClampSetting(VoiceVolume, 0.0f, 1.0f, Defaults.VoiceVolume, bChanged);
	ClampSetting(SubtitleScale, 0.5f, 2.0f, Defaults.SubtitleScale, bChanged);
	ClampSetting(Brightness, 0.5f, 1.5f, Defaults.Brightness, bChanged);
	ClampSetting(VhsStrength, 0.0f, 1.0f, Defaults.VhsStrength, bChanged);

	return bChanged;
}

// ---------- default sounds (Project Settings -> Horror Template)

void HorrorDefaultSounds::Fill(TObjectPtr<USoundBase>& Slot, FSetting Default)
{
	if (Slot || !Default)
	{
		return;
	}

	const TSoftObjectPtr<USoundBase>& DefaultSound = UHorrorProjectSettings::Get()->*Default;
	if (!DefaultSound.IsNull())
	{
		Slot = DefaultSound.LoadSynchronous();
	}
}

void HorrorDefaultSounds::FillArray(TArray<TObjectPtr<USoundBase>>& Slots, FSettingList Default)
{
	if (!Slots.IsEmpty() || !Default)
	{
		return;
	}

	for (const TSoftObjectPtr<USoundBase>& DefaultSound : UHorrorProjectSettings::Get()->*Default)
	{
		if (USoundBase* Loaded = DefaultSound.IsNull() ? nullptr : DefaultSound.LoadSynchronous())
		{
			Slots.Add(Loaded);
		}
	}
}

void HorrorDefaultSounds::PlayUI(const UObject* WorldContextObject, FSetting Sound)
{
	TObjectPtr<USoundBase> Loaded;
	Fill(Loaded, Sound);
	if (Loaded)
	{
		// UI sound: plays while the game is paused
		UGameplayStatics::PlaySound2D(WorldContextObject, Loaded, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bIsUISound*/ true);
	}
}

// ---------- settings subsystem

void UHorrorSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadSettings();
	ApplyGlobal();
}

UHorrorSettingsSubsystem* UHorrorSettingsSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UHorrorSettingsSubsystem>() : nullptr;
}

// ---------------------------------------------------------------- load / save

void UHorrorSettingsSubsystem::LoadSettings()
{
	Settings = FHorrorSettingsData();

	FString Text;
	if (!GConfig || !GConfig->GetString(HorrorSettingsPrivate::Section, HorrorSettingsPrivate::Key, Text, GGameUserSettingsIni) || Text.IsEmpty())
	{
		return;
	}

	int32 Version = 0;
	GConfig->GetInt(HorrorSettingsPrivate::Section, HorrorSettingsPrivate::VersionKey, Version, GGameUserSettingsIni);
	if (Version != HorrorSettingsPrivate::SettingsVersion)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Horror settings: saved version %d, expected %d - using the defaults."),
			Version, HorrorSettingsPrivate::SettingsVersion);
		SaveSettings();
		return;
	}

	// fields missing in an older file keep their defaults
	FHorrorSettingsData Loaded;
	if (FHorrorSettingsData::StaticStruct()->ImportText(*Text, &Loaded, nullptr, PPF_None, GLog, TEXT("FHorrorSettingsData")))
	{
		if (Loaded.Sanitize())
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Horror settings: some saved values were out of range and were clamped."));
		}
		Settings = Loaded;
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Horror settings could not be read, using defaults."));
	}
}

void UHorrorSettingsSubsystem::SaveSettings()
{
	if (!GConfig)
	{
		return;
	}

	FString Text;
	const FHorrorSettingsData Defaults;
	FHorrorSettingsData::StaticStruct()->ExportText(Text, &Settings, &Defaults, nullptr, PPF_None, nullptr);

	GConfig->SetString(HorrorSettingsPrivate::Section, HorrorSettingsPrivate::Key, *Text, GGameUserSettingsIni);
	GConfig->SetInt(HorrorSettingsPrivate::Section, HorrorSettingsPrivate::VersionKey, HorrorSettingsPrivate::SettingsVersion, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UHorrorSettingsSubsystem::SetSettings(const FHorrorSettingsData& NewSettings, bool bSave)
{
	Settings = NewSettings;

	// a struct built in a graph has no clamping: e.g. an unconnected "Make" pin gives FOV 0 (black screen)
	if (Settings.Sanitize())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Set Settings: values out of range were clamped (FOV %.0f, subtitle size %.2f, brightness %.2f). Check the settings widget."),
			Settings.FieldOfView, Settings.SubtitleScale, Settings.Brightness);
	}

	if (bSave)
	{
		SaveSettings();
	}

	ApplyGlobal();
	ApplyNow(GetGameInstance());
	OnSettingsChanged.Broadcast(Settings);
}

// ---------------------------------------------------------------- apply

void UHorrorSettingsSubsystem::ApplyGlobal()
{
	UHorrorCameraLibrary::SetCameraShakeIntensity(Settings.CameraShake);

	if (GEngine)
	{
		GEngine->DisplayGamma = HorrorSettingsPrivate::DefaultGamma * FMath::Clamp(Settings.Brightness, 0.5f, 1.5f);
	}
}

void UHorrorSettingsSubsystem::ApplyNow(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		const UGameInstance* GameInstance = GetGameInstance();
		World = GameInstance ? GameInstance->GetWorld() : nullptr;
	}
	if (!World)
	{
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0);
	if (PlayerController)
	{
		ApplyToPlayer(PlayerController);
	}
	else
	{
		ApplyAudio(World);
		ApplyPicture(World);
	}
}

void UHorrorSettingsSubsystem::ApplyToPlayer(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		return;
	}

	ApplyGlobal();
	ApplyAudio(PlayerController->GetWorld());
	ApplyPicture(PlayerController->GetWorld());

	if (AHorrorPlayerPawn* Pawn = Cast<AHorrorPlayerPawn>(PlayerController->GetPawn()))
	{
		Pawn->SetLookSettings(Settings.MouseSensitivity, Settings.bInvertY);
		Pawn->SetToggleCrouch(Settings.bToggleCrouch);

		if (UHeadBobComponent* HeadBob = Pawn->GetHeadBob())
		{
			HeadBob->SetBobEnabled(Settings.bHeadBob);
		}

		if (UFocusZoomComponent* FocusZoom = Pawn->GetFocusZoom())
		{
			FocusZoom->SetBaseFieldOfView(Settings.FieldOfView);
		}
	}

	if (UMonologueComponent* Monologue = PlayerController->FindComponentByClass<UMonologueComponent>())
	{
		Monologue->SetSubtitlesEnabled(Settings.bSubtitles);
	}

	if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(PlayerController))
	{
		if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
		{
			HUD->ApplySettings(Settings);
		}
	}
}

void UHorrorSettingsSubsystem::ApplyAudio(UWorld* World)
{
	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	USoundMix* Mix = Project ? Project->SettingsSoundMix.LoadSynchronous() : nullptr;
	if (!World || !Mix)
	{
		return;
	}

	// pushing the same mix again only refreshes it
	UGameplayStatics::PushSoundMixModifier(World, Mix);

	const auto SetVolume = [World, Mix](const TSoftObjectPtr<USoundClass>& ClassPtr, float Volume)
	{
		if (USoundClass* SoundClass = ClassPtr.LoadSynchronous())
		{
			UGameplayStatics::SetSoundMixClassOverride(World, Mix, SoundClass, FMath::Clamp(Volume, 0.0f, 1.0f), 1.0f, 0.0f, true);
		}
	};

	SetVolume(Project->MasterSoundClass, Settings.MasterVolume);
	SetVolume(Project->MusicSoundClass, Settings.MusicVolume);
	SetVolume(Project->EffectsSoundClass, Settings.EffectsVolume);
	SetVolume(Project->VoiceSoundClass, Settings.VoiceVolume);
}

void UHorrorSettingsSubsystem::ApplyPicture(UWorld* World)
{
	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	UMaterialParameterCollection* Parameters = Project ? Project->HorrorParameters.LoadSynchronous() : nullptr;
	if (World && Parameters && !Project->VhsStrengthParameter.IsNone())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(World, Parameters, Project->VhsStrengthParameter, FMath::Clamp(Settings.VhsStrength, 0.0f, 1.0f));
	}
}

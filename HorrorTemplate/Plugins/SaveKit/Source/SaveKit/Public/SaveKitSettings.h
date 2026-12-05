// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPtr.h"
#include "SaveKitTypes.h"
#include "SaveKitSettings.generated.h"

class UWorld;

UCLASS(Config = Game, defaultconfig, meta = (DisplayName = "Save Kit"))
class SAVEKIT_API USaveKitSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// ---------------- Files ----------------
	
	UPROPERTY(Config, EditAnywhere, Category = "Files")
	ESaveKitStorage Storage = ESaveKitStorage::Auto;

	/** Podkatalog w Saved/. Osobny od Saved/SaveGames (UGameplayStatics::SaveGameToSlot), żeby nie mieszać plików. */
	UPROPERTY(Config, EditAnywhere, Category = "Files")
	FString SaveDirectory = TEXT("SaveKit");

	UPROPERTY(Config, EditAnywhere, Category = "Files")
	ESaveKitCompression Compression = ESaveKitCompression::Oodle;

	/** Trzymaj poprzednią wersję slotu jako .bak (fallback przy uszkodzeniu). Koszt: rename, nie kopia. */
	UPROPERTY(Config, EditAnywhere, Category = "Files")
	bool bKeepBackup = true;

	// ---------------- Versioning ----------------

	/** Podbijaj, gdy zmieniasz format SerializeCustomData. Trafia do SerializeCustomData(Ar, DataVersion). */
	UPROPERTY(Config, EditAnywhere, Category = "Versioning", meta = (ClampMin = "1"))
	int32 GameDataVersion = 1;

	// ---------------- Autosave ----------------

	UPROPERTY(Config, EditAnywhere, Category = "Autosave", meta = (ClampMin = "0", ClampMax = "50"))
	int32 MaxAutosaveSlots = 5;

	/** Prefiks slotów puli autosave'ów: "Autosave" -> "Autosave_1", "Autosave_2"... */
	UPROPERTY(Config, EditAnywhere, Category = "Autosave", meta = (EditCondition = "MaxAutosaveSlots > 0"))
	FString AutosavePoolPrefix = TEXT("Autosave");

	/** Tryb klasyczny (MaxAutosaveSlots = 0): autosave slotu "Slot_0" trafia do "Slot_0<Suffix>". */
	UPROPERTY(Config, EditAnywhere, Category = "Autosave")
	FString AutosaveSuffix = TEXT("_Auto");

	/** 0 = brak automatycznego timera (AutoSave() wołasz sam). */
	UPROPERTY(Config, EditAnywhere, Category = "Autosave", meta = (ClampMin = "0", Units = "s"))
	float AutosaveIntervalSeconds = 0.f;

	// ---------------- Thumbnail ----------------

	/** Zrzut viewportu (bez UI) zapisywany jako JPEG w pliku save'a. Kompresja w tle. */
	UPROPERTY(Config, EditAnywhere, Category = "Thumbnail")
	bool bCaptureThumbnail = true;

	UPROPERTY(Config, EditAnywhere, Category = "Thumbnail", meta = (EditCondition = "bCaptureThumbnail"))
	bool bThumbnailForAutosaves = false;

	UPROPERTY(Config, EditAnywhere, Category = "Thumbnail", meta = (ClampMin = "32", ClampMax = "1920", EditCondition = "bCaptureThumbnail"))
	int32 ThumbnailWidth = 384;

	UPROPERTY(Config, EditAnywhere, Category = "Thumbnail", meta = (ClampMin = "1", ClampMax = "100", EditCondition = "bCaptureThumbnail"))
	int32 ThumbnailQuality = 85;

	// ---------------- World ----------------

	/** Po każdym załadowaniu mapy (przy aktywnej sesji) odtwórz jej stan + obiekty Global. */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	bool bAutoApplyOnMapLoad = true;

	/** Sublevele / komórki World Partition: odtwarzaj stan przy wczytaniu, zapamiętuj przy wyładowaniu. */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	bool bTrackStreamingLevels = true;

	/** Przy opuszczaniu mapy zapamiętaj jej stan w sesji (bez zapisu na dysk) - powrót do mapy ją odtworzy. */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	bool bCaptureOnTravel = true;

	/**
	 * Szukaj komponentów ISaveKitSaveable także na aktorach, które same interfejsu nie implementują.
	 * Wyłącz dla dużych światów, jeśli zapisywalne komponenty zawsze siedzą na zapisywalnych aktorach.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	bool bScanComponentsOfNonSaveableActors = true;

	/**
	 * Mapy, w których nic nie jest zapisywane ani odtwarzane: menu główne,
	 * a przy seamless travel także mapa przejściowa (Transition Map).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TArray<TSoftObjectPtr<UWorld>> IgnoredMaps;

	// ---------------- Performance ----------------
	
	UPROPERTY(Config, EditAnywhere, Category = "Performance", meta = (ClampMin = "0.5", ClampMax = "33", Units = "ms"))
	float ApplyTimeBudgetMs = 4.f;

	// ---------------- Network ----------------

	UPROPERTY(Config, EditAnywhere, Category = "Network")
	ESaveKitClientSavePolicy ClientSavePolicy = ESaveKitClientSavePolicy::GlobalOnly;
};


// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "SaveKitTypes.generated.h"

SAVEKIT_API DECLARE_LOG_CATEGORY_EXTERN(LogSaveKit, Log, All);

/** Gdzie trafia stan obiektu. */
UENUM(BlueprintType)
enum class ESaveKitScope : uint8
{
	/** Stan należy do levelu (sublevelu / mapy WP), w którym leży aktor. Przeżywa zmianę mapy. */
	Level,
	/** Stan globalny (gracz, GameState, subsystemy). Przebudowywany przy każdym zapisie, nakładany w każdej mapie. */
	Global
};

UENUM(BlueprintType)
enum class ESaveKitSlotStatus : uint8
{
	Ok,
	/** Plik uszkodzony (zły magic, CRC, ucięty). */
	Corrupted,
	/** Plik z nowszej wersji formatu - nie umiemy go odczytać. */
	Unsupported
};

UENUM(BlueprintType)
enum class ESaveKitLoadMode : uint8
{
	/** Wczytaj dane, otwórz zapisaną mapę i odtwórz świat po jej załadowaniu. */
	OpenSavedMap,
	/** Wczytaj dane i od razu odtwórz je w AKTUALNYM świecie (świat musi być "świeży"). */
	ApplyToCurrentWorld,
	/**
	 * Tylko wczytaj dane do sesji - mapę otwierasz sam (np. własnym ServerTravel na GetSessionMapName()).
	 * Przy bAutoApplyOnMapLoad = true stan nałoży się sam po załadowaniu mapy; w przeciwnym razie wołasz ApplyToWorld().
	 */
	DataOnly
};

UENUM()
enum class ESaveKitStorage : uint8
{
	/** PC (Windows / Linux / Mac): pliki. Konsole: systemowy zapis platformy. */
	Auto,
	/** Pliki w Saved/<SaveDirectory> z kopią .bak - tylko PC. */
	Files,
	/** ISaveGameSystem platformy (Xbox Connected Storage, PlayStation SaveData). Na PC: Saved/SaveGames - do testów. */
	PlatformSaveSystem
};

UENUM()
enum class ESaveKitCompression : uint8
{
	None,
	Oodle,
	Zlib
};

UENUM()
enum class ESaveKitClientSavePolicy : uint8
{
	// Klient w multiplayerze nie zapisuje nic
	Disabled,
	// Klient zapisuje tylko obiekty Global z bSaveOnClient
	GlobalOnly
};

/**
 * Zasady zapisu obiektu - zwracane przez ISaveKitSaveable::GetSavePolicy().
 * Jedno wywołanie zamiast pięciu osobnych (ważne dla obiektów BP - każde wywołanie to ProcessEvent).
 */
USTRUCT(BlueprintType)
struct SAVEKIT_API FSaveKitPolicy
{
	GENERATED_BODY()

	/**
	 * true = obiekt (i jego komponenty) pomijany przy zapisie.
	 * Wszystkie pola mają celowo domyślną wartość "zero": Blueprint, który implementuje interfejs,
	 * ale nie nadpisuje GetSavePolicy, może zwrócić wyzerowaną strukturę - i nadal działa poprawnie.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	bool bExcludeFromSave = false;

	/**
	 * Stałe ID. None = automatyczne (nazwa aktora postawionego w levelu, albo ID dynamiczne dla bRespawn).
	 * Wymagane dla aktorów spawnowanych w runtime, których nie chcesz respawnować (np. gracz, managery).
	 * Ignorowane dla komponentów (identyfikowane po nazwie w ownerze).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	FName Id = NAME_None;

	/** Ignorowane dla komponentów (dziedziczą zakres po ownerze). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	ESaveKitScope Scope = ESaveKitScope::Level;

	/** Aktor spawnowany w runtime - przy wczytaniu zostanie zespawnowany ponownie (klasa + transform). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	bool bRespawn = false;

	/** Zapisuj i przywracaj transform aktora (np. przesuwalne obiekty fizyczne). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	bool bSaveTransform = false;

	/**
	 * Razem z bSaveTransform: transform przywracany TYLKO w świecie otwartym przez LoadGame,
	 * a nie po zwykłym przejściu między mapami.
	 * Typowo dla postaci gracza ze Scope = Global w grze z wieloma mapami: przy przejściu gracz staje
	 * na PlayerStart (np. przy drzwiach), a po wczytaniu save'a - tam, gdzie zapisał grę.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit", meta = (EditCondition = "bSaveTransform"))
	bool bRestoreTransformOnlyOnLoad = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SaveKit")
	bool bSaveOnClient = false;
};

/** Informacje o slocie - odczytywane z nagłówka pliku, bez czytania danych świata. */
USTRUCT(BlueprintType)
struct SAVEKIT_API FSaveKitSlotInfo
{
	GENERATED_BODY()

	/** Nazwa pliku (bez rozszerzenia). */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FString SlotName;

	/** Nazwa widoczna dla gracza. */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	ESaveKitSlotStatus Status = ESaveKitSlotStatus::Ok;

	/** Dane odczytane z kopii .bak (główny plik uszkodzony / brak). */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	bool bFromBackup = false;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	bool bIsAutosave = false;

	/** Dla autosave'a: slot ręczny, do którego należy. */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FString ParentSlotName;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FDateTime SavedAtUtc;

	/** Wyliczane przy odczycie (SavedAtUtc w strefie czasowej gracza). */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FDateTime SavedAtLocal;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FTimespan PlayTime;

	/** Długa nazwa pakietu mapy, np. /Game/Maps/GameLevel. */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	FString MapName;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	int32 GameDataVersion = 0;

	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	bool bHasThumbnail = false;

	/** Dowolne dane gry do pokazania w menu (pieniądze, rozdział...). Ustawiane przez SetSessionMetadata. */
	UPROPERTY(BlueprintReadOnly, Category = "SaveKit")
	TMap<FName, FString> Metadata;
};

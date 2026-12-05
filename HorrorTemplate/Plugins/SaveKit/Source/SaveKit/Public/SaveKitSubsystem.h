// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Task.h"
#include "UObject/ObjectKey.h"
#include "SaveKitData.h"
#include "SaveKitStorage.h"
#include "SaveKitTypes.h"
#include "SaveKitSubsystem.generated.h"

class AActor;
class ULevel;
class UTexture2D;
class USaveKitSettings;
class IImageWrapperModule;
class IStorage;

namespace SaveKit
{
	struct FWriteJob;
	struct FLoadResult;
	struct FApplyContext;
	struct FApplyItem;
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSaveKitSlotEvent, const FString&, SlotName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSaveKitSlotResultEvent, const FString&, SlotName, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSaveKitProgressEvent, float, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSaveKitRestoreFinishedEvent, bool, bFullWorld);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSaveKitSimpleEvent);

/**
 *  - Zapis: zbieranie stanu na game thread (szybkie), serializacja + kompresja + I/O na wątku w tle.
 *  - Odczyt: plik czytany i parsowany w tle, nakładanie na świat rozłożone na klatki (budżet ms).
 *  - Sesja trzyma stan wszystkich odwiedzonych leveli w pamięci - zapis nie czyta niczego z dysku.
 */
UCLASS()
class SAVEKIT_API USaveKitSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USaveKitSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// =========================================================== Session

	// Nowa gra: czyści sesję i ustawia aktywny slot. Nic nie zapisuje
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void StartNewGame(const FString& SlotName, const FString& DisplayName, bool bDeleteExistingSlot = true);

	/** Zamyka sesję (np. powrót do menu głównego). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void EndSession();

	UFUNCTION(BlueprintPure, Category = "SaveKit|Session")
	bool HasActiveSession() const { return bSessionActive; }

	UFUNCTION(BlueprintPure, Category = "SaveKit|Session")
	FString GetActiveSlot() const { return ActiveSlot; }

	UFUNCTION(BlueprintPure, Category = "SaveKit|Session")
	FString GetActiveDisplayName() const { return ActiveDisplayName; }

	/** Zmienia slot/nazwę docelową bez czyszczenia sesji (np. "zapisz jako"). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void SetActiveSlot(const FString& SlotName, const FString& DisplayName);

	UFUNCTION(BlueprintPure, Category = "SaveKit|Session")
	FTimespan GetPlayTime() const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void SetPlayTimePaused(bool bPaused);

	/** Dane widoczne w liście slotów bez wczytywania gry (pieniądze, rozdział, poziom...). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void SetSessionMetadata(FName Key, const FString& Value);

	UFUNCTION(BlueprintPure, Category = "SaveKit|Session")
	bool GetSessionMetadata(FName Key, FString& OutValue) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Session")
	void RemoveSessionMetadata(FName Key);

	// =========================================================== Save

	/** Zapis asynchroniczny. Pusty SlotName = aktywny slot. Zwraca false, jeśli zapis nie wystartował. */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	bool SaveGame(const FString& SlotName = TEXT(""));

	/** Zapis do "<AktywnySlot><AutosaveSuffix>". */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	bool AutoSave();

	/** Zapamiętuje stan świata w sesji (bez zapisu na dysk). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	void CaptureWorldState();

	UFUNCTION(BlueprintPure, Category = "SaveKit|Save")
	bool CanSaveNow() const;

	/** Blokada z poziomu gry (cutscenki, walka...). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	void SetSaveBlocked(bool bBlocked) { bSaveBlockedByGame = bBlocked; }
	
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	void AddSaveBlocker(FName Owner) { SaveBlockers.Add(Owner); }

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	void RemoveSaveBlocker(FName Owner) { SaveBlockers.Remove(Owner); }
	
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Platform")
	void SetPlatformUserFromControllerId(int32 ControllerId);

	/** Mapa wpisywana do nagłówka slotu (długa nazwa pakietu). Wołaj z OnBeforeSave. */
	void SetSessionMapName(const FString& InMapName) { SessionMapName = InMapName; }

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	void SetAutosaveEnabled(bool bEnabled) { bAutosaveEnabled = bEnabled; }

	UFUNCTION(BlueprintPure, Category = "SaveKit|Save")
	bool IsSaving() const { return bSaveInFlight; }

	// =========================================================== Load

	/**
	 * Wczytanie asynchroniczne. Patrz ESaveKitLoadMode.
	 * OpenLevelOptions - opcje dla OpenLevel w trybie OpenSavedMap, np. "listen" dla hosta w coop.
	 * Coop w trakcie sesji (klienci połączeni): użyj DataOnly i przenieś wszystkich własnym ServerTravel
	 * na GetSessionMapName() - stan nałoży się sam po załadowaniu mapy.
	 */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Load")
	bool LoadGame(const FString& SlotName, ESaveKitLoadMode Mode = ESaveKitLoadMode::OpenSavedMap, const FString& OpenLevelOptions = TEXT(""));

	/** Długa nazwa mapy sesji (np. /Game/Maps/L_Apron) - po LoadGame: mapa, na której zapisano grę. */
	UFUNCTION(BlueprintPure, Category = "SaveKit|Load")
	FString GetSessionMapName() const { return SessionMapName; }

	/**
	 * true, gdy bieżący świat został otwarty przez wczytanie save'a (LoadGame),
	 * false po zwykłym przejściu między mapami albo przy nowej grze.
	 */
	UFUNCTION(BlueprintPure, Category = "SaveKit|Load")
	bool IsWorldFromSaveFile() const { return bWorldFromSaveFile; }
	
	UFUNCTION(BlueprintPure, Category = "SaveKit|Load")
	bool WasTransformRestored(const AActor* Actor) const { return Actor && TransformRestoredActors.Contains(FObjectKey(Actor)); }
	
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Load")
	void ClearWorldFromSaveFile() { bWorldFromSaveFile = false; }

	/** Odtwarza sesję w bieżącym świecie (gdy bAutoApplyOnMapLoad = false albo tryb DataOnly). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Load")
	bool ApplyToWorld();

	UFUNCTION(BlueprintPure, Category = "SaveKit|Load")
	bool IsLoading() const { return bLoadInFlight || IsRestoring(); }

	UFUNCTION(BlueprintPure, Category = "SaveKit|Load")
	bool IsRestoring() const;

	/**
	 * Nakłada dane z sesji na pojedynczego aktora - np. PlayerState/PlayerController/pawn gracza,
	 * który dołącza (coop) albo spawnuje się później niż start mapy. Można wołać przed BeginPlay świata.
	 *
	 * Dane danego ID są nakładane w danym świecie tylko RAZ: pawn zespawnowany ponownie
	 * (np. po śmierci) nie dostanie ich drugi raz. Wyjątek: po CaptureActor (gracz wyszedł z gry)
	 * jego dane zostaną nałożone ponownie, gdy wróci. bForce = nałóż mimo wszystko.
	 * Zwraca false, jeśli nic nie nałożono.
	 */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Load")
	bool RestoreActor(AActor* Actor, bool bForce = false);

	/**
	 * Zapamiętuje w sesji (bez zapisu na dysk) aktualny stan jednego aktora.
	 * Wołaj, gdy aktor zaraz zniknie, a jego stan ma przetrwać - np. w Logout dla PlayerState,
	 * PlayerControllera i pawna gracza, który wychodzi z sesji coop.
	 */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Save")
	bool CaptureActor(AActor* Actor);

	// =========================================================== Non-actor objects

	/**
	 * Rejestruje obiekt spoza świata (subsystem, manager w GameInstance...) implementujący ISaveKitSaveable.
	 * Zapisywany w zakresie Global pod podanym ID. Trzymany jako weak pointer.
	 *
	 * Dane dostaje raz na wczytanie: zaraz po LoadGame (przed otwarciem mapy - BeginPlay aktorów widzi
	 * już wczytany stan) albo przy rejestracji, jeśli rejestruje się po wczytaniu.
	 * Przy przejściach między mapami NIE jest nadpisywany - jego stan w pamięci jest aktualny.
	 */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Objects")
	void RegisterObject(UObject* Object, FName Id);

	/** Zapamiętuje stan obiektu w sesji i wyrejestrowuje go (ponowna rejestracja pod tym ID przywróci stan). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Objects")
	void UnregisterObject(UObject* Object);

	// =========================================================== Slots

	/** Czyta tylko nagłówki plików - szybkie. Posortowane od najnowszego. */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	TArray<FSaveKitSlotInfo> GetAllSlots(bool bIncludeAutosaves = true) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	bool GetSlotInfo(const FString& SlotName, FSaveKitSlotInfo& OutInfo) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	bool GetNewestSlot(FSaveKitSlotInfo& OutInfo, bool bIncludeAutosaves = true) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	bool HasAnySave() const;

	UFUNCTION(BlueprintPure, Category = "SaveKit|Slots")
	bool DoesSlotExist(const FString& SlotName) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	bool DeleteSlot(const FString& SlotName, bool bAlsoDeleteAutosave = true);

	/** Usuwa uszkodzone sloty. Zwraca liczbę usuniętych. */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	int32 DeleteInvalidSlots(bool bIncludeUnsupported = false);

	/** Miniatura slotu jako tekstura (czyta tylko fragment pliku). */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	UTexture2D* LoadThumbnail(const FString& SlotName) const;

	/** Litery, cyfry, '_' i '-', max 64 znaki. */
	UFUNCTION(BlueprintPure, Category = "SaveKit|Slots")
	static bool IsValidSlotName(const FString& SlotName);

	/** Pierwsza wolna nazwa "Prefix_N". */
	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	FString MakeUniqueSlotName(const FString& Prefix = TEXT("Slot")) const;

	UFUNCTION(BlueprintCallable, Category = "SaveKit|Slots")
	bool IsDisplayNameTaken(const FString& DisplayName) const;

	UFUNCTION(BlueprintPure, Category = "SaveKit|Slots")
	FString GetAutosaveSlotName(const FString& SlotName) const;

	UFUNCTION(BlueprintPure, Category = "SaveKit|Slots")
	bool IsAutosaveSlotName(const FString& SlotName) const;
	void SetPlatformUser(FPlatformUserId User);

	// =========================================================== Events

	/** Przed zebraniem stanu - dobre miejsce na SetSessionMetadata. */
	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitSlotEvent OnBeforeSave;

	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitSlotResultEvent OnSaveFinished;

	/** Plik wczytany do sesji (przed odtworzeniem świata). */
	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitSlotResultEvent OnSlotDataLoaded;

	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitSimpleEvent OnRestoreStarted;

	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitProgressEvent OnRestoreProgress;

	/** Koniec dowolnego odtwarzania (pełny świat albo pojedynczy streamowany level). */
	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitRestoreFinishedEvent OnRestoreFinished;

	/** Pełny świat odtworzony - tu zdejmij loading screen. */
	UPROPERTY(BlueprintAssignable, Category = "SaveKit|Events")
	FSaveKitSimpleEvent OnLoadComplete;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString TempNewSaveName;

private:
	using FSessionData = SaveKit::FSessionData;

	// ---------------- save
	bool SaveInternal(const FString& SlotName, bool bAutosave);
	bool CanSaveNowInternal(FString* OutReason) const;
	void FillSlotMeta(FSaveKitSlotInfo& Meta, const FString& SlotName, bool bAutosave) const;
	void LaunchWrite(TSharedRef<SaveKit::FWriteJob> Job);
	void HandleSaveWritten(const FString& SlotName, bool bSuccess, const FString& Error);
	bool ShouldCaptureThumbnail(bool bAutosave) const;
	void RequestThumbnail(TSharedRef<SaveKit::FWriteJob> Job);
	void HandleScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Colors);
	bool HandleScreenshotTimeout(float DeltaTime);
	void FinishThumbnailWait();
	bool TickAutosave(float DeltaTime);

	// ---------------- load 
	void HandleLoadRead(const FString& SlotName, ESaveKitLoadMode Mode, const FString& OpenLevelOptions, TSharedRef<SaveKit::FLoadResult> Result);
	void ResetSessionState();
	void StartPlayTime(const FTimespan& Initial);
	bool ApplyRegisteredObject(UObject* Object, FName Id);
	void ApplyRegisteredObjects();

	// ---------------- slots 
	FString GetParentSlotName(const FString& SlotName) const;
	
	bool UsesAutosavePool() const;
	bool IsAutosavePoolSlotName(const FString& SlotName) const;
	FString PickAutosavePoolSlot() const;

	// ---------------- identity & capture
	bool IdentifyActor(AActor* Actor, FName LevelKey, bool bAssignDynamicId, bool bAllowBeingDestroyed, SaveKit::FIdentity& Out);
	FName AssignDynamicId(const AActor* Actor);
	FName GetLevelKey(const UWorld* World, const ULevel* Level) const;
	static FString GetWorldPackageName(const UWorld* World);
	static bool IsPlacedActor(const AActor* Actor);
	static bool HasSaveableComponent(const AActor* Actor);
	bool HasSaveGameProperties(const UClass* Class);
	void WriteObject(UObject* Object, SaveKit::FObjectData& Out, int32 DataVersion);
	void ReadObject(UObject* Object, const SaveKit::FObjectData& In, const SaveKit::FVersionInfo& Version, bool bApplyVersion);
	bool BuildActorRecord(AActor* Actor, const SaveKit::FIdentity& Ident, int32 VersionIndex, int32 DataVersion, SaveKit::FActorRecord& Out);
	void CaptureInto(UWorld* World, FSessionData& Target, bool bGlobalOnly, ULevel* OnlyLevel);
	int32 FindOrAddCurrentVersion(FSessionData& Target);

	// ---------------- apply
	void ScheduleFullApply(UWorld* World);
	void CancelPendingFullApply();
	bool TickPendingFullApply(float DeltaTime);
	void StartApply(UWorld* World, TConstArrayView<ULevel*> Levels, bool bFullWorld);
	void BuildLevelItems(UWorld* World, ULevel* Level, SaveKit::FApplyContext& Ctx);
	void BuildGlobalItems(UWorld* World, SaveKit::FApplyContext& Ctx);
	bool TickApply(float DeltaTime);
	void ExecuteItem(UWorld* World, const SaveKit::FApplyItem& Item, SaveKit::FApplyContext& Ctx);
	void ApplyActorRecord(AActor* Actor, const SaveKit::FActorRecord& Record, int32 CurrentVersionIndex);
	const SaveKit::FVersionInfo& ResolveVersion(const SaveKit::FActorRecord& Record, int32 CurrentVersionIndex, bool& bOutApply) const;
	const SaveKit::FActorRecord* FindRecord(FName BucketKey, FName Id) const;
	void FinishApply();
	void AbortApply();
	bool IsLevelPendingInApply(const ULevel* Level) const;
	void MarkDestroyed(FName BucketKey, FName Id);
	void FlushPendingDestroyed();

	// ---------------- world tracking
	UWorld* GetGameWorld() const;
	bool IsOurGameWorld(const UWorld* World) const;
	bool IsIgnoredWorld(const UWorld* World) const;
	void ResetWorldTracking(UWorld* World);
	void ResetWorldTrackingIfNeeded(UWorld* World);
	bool IsLevelAuthoritative(const ULevel* Level, FName LevelKey) const;
	bool IsGlobalAuthoritative() const;
	void BindWorld(UWorld* World);
	void HandleWorldInitializedActors(const UWorld::FActorsInitializedParams& Params);
	void HandlePostLoadMap(UWorld* World);
	void TryAutoApply(UWorld* World);
	void HandleLevelAdded(ULevel* Level, UWorld* World);
	void HandleLevelRemoving(ULevel* Level, UWorld* World);
	void HandleWorldBeginTearDown(UWorld* World);
	void HandleActorDestroyed(AActor* Actor);
	
	void DeletePoolAutosavesOf(const FString& ParentSlot);
	TSet<FName> SaveBlockers;

	// =========================================================== State
	
	UPROPERTY()
	const USaveKitSettings* Settings = nullptr;

	IImageWrapperModule* ImageWrapperModule = nullptr;
	TSet<FName> IgnoredMapNames;
	TSharedPtr<SaveKit::IStorage, ESPMode::ThreadSafe> Storage;

	// Sesja
	FSessionData Session;
	bool bSessionActive = false;
	FString ActiveSlot;
	FString ActiveDisplayName;
	FString SessionMapName;
	TMap<FName, FString> SessionMetadata;
	TMap<FObjectKey, FName> DynamicIds;
	TMap<FName, TWeakObjectPtr<UObject>> RegisteredObjects;

	TSet<FName> AppliedRegisteredIds;
	TMap<TObjectKey<UClass>, bool> SaveGamePropsCache;
	TOptional<SaveKit::FVersionInfo> CurrentVersion;

	// Czas gry
	FTimespan PlayTimeAccumulated;
	double PlayTimeStartSeconds = 0.0;
	bool bPlayTimeRunning = false;

	// Flagi
	bool bSaveBlockedByGame = false;
	bool bAutosaveEnabled = true;
	bool bSaveInFlight = false;
	bool bLoadInFlight = false;
	bool bApplyOnNextMapLoad = false;
	bool bDeinitialized = false;
	bool bCapturing = false;
	
	TWeakObjectPtr<UWorld> TrackedWorld;
	TWeakObjectPtr<UWorld> BoundWorld;
	TSet<TObjectKey<ULevel>> AppliedLevels;
	TSet<FName> AppliedGlobalIds;

	TSet<FObjectKey> RestoredActors;
	TSet<FObjectKey> TransformRestoredActors;
	bool bGlobalApplied = false;
	bool bTrackingStale = true;
	bool bTrackedWorldIgnored = false;
	
	bool bWorldFromSaveFile = false;
	bool bPendingWorldFromSaveFile = false;
	
	TSharedPtr<SaveKit::FApplyContext> ApplyContext;
	FTSTicker::FDelegateHandle ApplyTicker;
	TWeakObjectPtr<UWorld> PendingApplyWorld;
	FTSTicker::FDelegateHandle PendingApplyTicker;
	TArray<TPair<FName, FName>> PendingDestroyed;
	
	UE::Tasks::FTask IoTask;
	TSharedPtr<SaveKit::FWriteJob> PendingThumbnailJob;
	FDelegateHandle ScreenshotHandle;
	FTSTicker::FDelegateHandle ScreenshotTimeoutTicker;
	FTSTicker::FDelegateHandle AutosaveTicker;
	
	FDelegateHandle PostLoadMapHandle;
	FDelegateHandle WorldInitActorsHandle;
	FDelegateHandle LevelAddedHandle;
	FDelegateHandle LevelRemovedHandle;
	FDelegateHandle WorldTearDownHandle;
};

// MK Studios. 2026. All rights reserved.

#include "SaveKitSubsystem.h"

#include "SaveKitInternal.h"
#include "SaveKitSaveable.h"
#include "SaveKitSettings.h"

#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "IImageWrapperModule.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CoreDelegates.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"
#include "GameFramework/GameModeBase.h"

USaveKitSubsystem* USaveKitSubsystem::Get(const UObject* WorldContextObject)
{
	const UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
	return GI ? GI->GetSubsystem<USaveKitSubsystem>() : nullptr;
}

// ============================================================================ lifecycle

void USaveKitSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Settings = GetDefault<USaveKitSettings>();

	// Moduł ładujemy na game thread - wątek zapisu używa już tylko wskaźnika.
	ImageWrapperModule = FModuleManager::LoadModulePtr<IImageWrapperModule>(TEXT("ImageWrapper"));

	for (const TSoftObjectPtr<UWorld>& Map : Settings->IgnoredMaps)
	{
		if (!Map.IsNull())
		{
			IgnoredMapNames.Add(FName(*Map.ToSoftObjectPath().GetLongPackageName()));
		}
	}

	Storage = SaveKit::CreateStorage(*Settings);
	UE_LOG(LogSaveKit, Log, TEXT("Storage: %s"), Storage->GetName());

	PostLoadMapHandle     = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
	WorldInitActorsHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &ThisClass::HandleWorldInitializedActors);
	LevelAddedHandle      = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &ThisClass::HandleLevelAdded);
	LevelRemovedHandle    = FWorldDelegates::PreLevelRemovedFromWorld.AddUObject(this, &ThisClass::HandleLevelRemoving);
	WorldTearDownHandle   = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &ThisClass::HandleWorldBeginTearDown);

	if (Settings->AutosaveIntervalSeconds > 0.f)
	{
		AutosaveTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &ThisClass::TickAutosave), Settings->AutosaveIntervalSeconds);
	}

	// Świat mógł już wystartować (rzadkie, ale tanie do obsłużenia).
	if (UWorld* World = GetGameWorld())
	{
		if (World->AreActorsInitialized())
		{
			BindWorld(World);
		}
	}
}

void USaveKitSubsystem::Deinitialize()
{
	// Zapis czekający na screenshot - zapisz bez miniatury, nie gub danych.
	FinishThumbnailWait();

	if (IoTask.IsValid())
	{
		IoTask.Wait();
	}
	bDeinitialized = true;

	AbortApply();
	CancelPendingFullApply();

	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldInitActorsHandle);
	FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
	FWorldDelegates::PreLevelRemovedFromWorld.Remove(LevelRemovedHandle);
	FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);

	if (AutosaveTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(AutosaveTicker);
		AutosaveTicker.Reset();
	}

	Super::Deinitialize();
}

// ============================================================================ session

void USaveKitSubsystem::ResetSessionState()
{
	AbortApply();
	CancelPendingFullApply();

	Session.Reset();
	SessionMetadata.Reset();
	SessionMapName.Reset();
	DynamicIds.Reset();
	PendingDestroyed.Reset();
	bApplyOnNextMapLoad = false;
	
	AppliedLevels.Reset();
	AppliedGlobalIds.Reset();
	RestoredActors.Reset();
	TransformRestoredActors.Reset();
	AppliedRegisteredIds.Reset();
	bGlobalApplied = false;
	bTrackingStale = true;
	bWorldFromSaveFile = false;
	bPendingWorldFromSaveFile = false;
}

void USaveKitSubsystem::StartNewGame(const FString& SlotName, const FString& DisplayName, bool bDeleteExistingSlot)
{
	if (!IsValidSlotName(SlotName))
	{
		UE_LOG(LogSaveKit, Error, TEXT("StartNewGame: invalid slot name '%s'"), *SlotName);
		return;
	}

	ResetSessionState();

	if (bDeleteExistingSlot && !bSaveInFlight)
	{
		Storage->Delete(SlotName);
		Storage->Delete(GetAutosaveSlotName(SlotName));
		DeletePoolAutosavesOf(SlotName);
	}

	bSessionActive = true;
	ActiveSlot = SlotName;
	ActiveDisplayName = DisplayName.IsEmpty() ? SlotName : DisplayName;
	StartPlayTime(FTimespan::Zero());

	UE_LOG(LogSaveKit, Log, TEXT("New game started in slot '%s' (%s)"), *ActiveSlot, *ActiveDisplayName);
}

void USaveKitSubsystem::EndSession()
{
	ResetSessionState();
	bSessionActive = false;
	ActiveSlot.Reset();
	ActiveDisplayName.Reset();
	bPlayTimeRunning = false;
	PlayTimeAccumulated = FTimespan::Zero();
}

void USaveKitSubsystem::SetActiveSlot(const FString& SlotName, const FString& DisplayName)
{
	if (!IsValidSlotName(SlotName))
	{
		UE_LOG(LogSaveKit, Error, TEXT("SetActiveSlot: invalid slot name '%s'"), *SlotName);
		return;
	}
	ActiveSlot = GetParentSlotName(SlotName);
	if (!DisplayName.IsEmpty())
	{
		ActiveDisplayName = DisplayName;
	}
	bSessionActive = true;
}

void USaveKitSubsystem::StartPlayTime(const FTimespan& Initial)
{
	PlayTimeAccumulated = Initial;
	PlayTimeStartSeconds = FPlatformTime::Seconds();
	bPlayTimeRunning = true;
}

FTimespan USaveKitSubsystem::GetPlayTime() const
{
	if (!bPlayTimeRunning)
	{
		return PlayTimeAccumulated;
	}
	return PlayTimeAccumulated + FTimespan::FromSeconds(FPlatformTime::Seconds() - PlayTimeStartSeconds);
}

void USaveKitSubsystem::SetPlayTimePaused(bool bPaused)
{
	if (bPaused && bPlayTimeRunning)
	{
		PlayTimeAccumulated = GetPlayTime();
		bPlayTimeRunning = false;
	}
	else if (!bPaused && !bPlayTimeRunning && bSessionActive)
	{
		StartPlayTime(PlayTimeAccumulated);
	}
}

void USaveKitSubsystem::SetSessionMetadata(FName Key, const FString& Value)
{
	if (!Key.IsNone())
	{
		SessionMetadata.Add(Key, Value);
	}
}

bool USaveKitSubsystem::GetSessionMetadata(FName Key, FString& OutValue) const
{
	if (const FString* Found = SessionMetadata.Find(Key))
	{
		OutValue = *Found;
		return true;
	}
	return false;
}

void USaveKitSubsystem::RemoveSessionMetadata(FName Key)
{
	SessionMetadata.Remove(Key);
}

// ============================================================================ registered objects

void USaveKitSubsystem::RegisterObject(UObject* Object, FName Id)
{
	if (!IsValid(Object) || Id.IsNone() || !Object->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass()))
	{
		UE_LOG(LogSaveKit, Warning, TEXT("RegisterObject: object must be valid, implement ISaveKitSaveable and have an Id"));
		return;
	}

	RegisteredObjects.Add(Id, Object);

	// Rejestracja po wczytaniu save'a - nałóż dane od razu (raz na wczytanie).
	if (bSessionActive && !bLoadInFlight)
	{
		ApplyRegisteredObject(Object, Id);
	}
}

void USaveKitSubsystem::UnregisterObject(UObject* Object)
{
	for (auto It = RegisteredObjects.CreateIterator(); It; ++It)
	{
		if (It.Value().Get() != Object)
		{
			continue;
		}

		// Zapamiętaj stan w sesji - obiekt zarejestrowany ponownie pod tym ID dostanie go z powrotem.
		if (bSessionActive && !bDeinitialized && IsValid(Object) &&
			!ISaveKitSaveable::Execute_GetSavePolicy(Object).bExcludeFromSave)
		{
			ISaveKitSaveable::Execute_OnPreSave(Object);
			SaveKit::FActorRecord Record;
			Record.Flags = SaveKit::ERecordFlags::ActorData | SaveKit::ERecordFlags::StandaloneObject;
			Record.VersionIndex = FindOrAddCurrentVersion(Session);
			WriteObject(Object, Record.Data, Settings->GameDataVersion);
			Session.Buckets.FindOrAdd(SaveKit::GlobalBucketKey()).Actors.Add(It.Key(), MoveTemp(Record));
		}

		AppliedRegisteredIds.Remove(It.Key());
		It.RemoveCurrent();
	}
}

bool USaveKitSubsystem::ApplyRegisteredObject(UObject* Object, FName Id)
{
	if (!IsValid(Object) || AppliedRegisteredIds.Contains(Id))
	{
		return false;
	}

	const int32 CurrentIndex = FindOrAddCurrentVersion(Session); // przed FindRecord - może powiększyć tablicę wersji
	const SaveKit::FActorRecord* Record = FindRecord(SaveKit::GlobalBucketKey(), Id);
	if (!Record)
	{
		return false;
	}

	AppliedRegisteredIds.Add(Id);

	bool bApplyVersion = false;
	const SaveKit::FVersionInfo& Version = ResolveVersion(*Record, CurrentIndex, bApplyVersion);
	ReadObject(Object, Record->Data, Version, bApplyVersion);
	ISaveKitSaveable::Execute_OnSaveDataLoaded(Object);
	return true;
}

void USaveKitSubsystem::ApplyRegisteredObjects()
{
	// Kopia - OnSaveDataLoaded może rejestrować / wyrejestrowywać obiekty.
	const TArray<TPair<FName, TWeakObjectPtr<UObject>>> Objects = RegisteredObjects.Array();
	for (const TPair<FName, TWeakObjectPtr<UObject>>& Pair : Objects)
	{
		ApplyRegisteredObject(Pair.Value.Get(), Pair.Key);
	}
}

// ============================================================================ save

bool USaveKitSubsystem::CanSaveNowInternal(FString* OutReason) const
{
	auto Fail = [OutReason](const TCHAR* Reason)
	{
		if (OutReason) { *OutReason = Reason; }
		return false;
	};
	
	if (bSaveBlockedByGame || SaveBlockers.Num() > 0)    return Fail(TEXT("blocked by game"));

	if (bDeinitialized)                                  return Fail(TEXT("subsystem deinitialized"));
	if (bSaveBlockedByGame)                              return Fail(TEXT("blocked by game"));
	if (bSaveInFlight)                                   return Fail(TEXT("save already in progress"));
	if (bLoadInFlight)                                   return Fail(TEXT("load in progress"));
	if (IsRestoring())                                   return Fail(TEXT("world restore in progress"));

	const UWorld* World = GetGameWorld();
	if (World && World->bIsTearingDown)                  return Fail(TEXT("world is tearing down"));
	return true;
}

bool USaveKitSubsystem::CanSaveNow() const
{
	return CanSaveNowInternal(nullptr);
}

void USaveKitSubsystem::SetPlatformUserFromControllerId(int32 ControllerId)
{
	SetPlatformUser(IPlatformInputDeviceMapper::Get().GetPlatformUserForUserIndex(ControllerId));
}

bool USaveKitSubsystem::SaveGame(const FString& SlotName)
{
	const FString Target = SlotName.IsEmpty() ? ActiveSlot : SlotName;
	return SaveInternal(Target, IsAutosaveSlotName(Target));
}

bool USaveKitSubsystem::AutoSave()
{
	if (!bAutosaveEnabled || !bSessionActive)
	{
		return false;
	}

	if (UsesAutosavePool())
	{
		return SaveInternal(PickAutosavePoolSlot(), true);
	}

	if (ActiveSlot.IsEmpty())
	{
		return false;
	}
	return SaveInternal(GetAutosaveSlotName(ActiveSlot), true);
}

bool USaveKitSubsystem::TickAutosave(float)
{
	const UWorld* World = GetGameWorld();
	if (bAutosaveEnabled && bSessionActive && (UsesAutosavePool() || !ActiveSlot.IsEmpty()) && World && World->GetNetMode() != NM_Client && !IsIgnoredWorld(World) && CanSaveNow())
	{
		AutoSave();
	}
	
	return true;
}

void USaveKitSubsystem::CaptureWorldState()
{
	UWorld* World = GetGameWorld();
	if (!World || !bSessionActive || IsIgnoredWorld(World) || World->GetNetMode() == NM_Client || IsRestoring())
	{
		return;
	}
	CaptureInto(World, Session, /*bGlobalOnly*/ false, /*OnlyLevel*/ nullptr);
}

void USaveKitSubsystem::FillSlotMeta(FSaveKitSlotInfo& Meta, const FString& SlotName, bool bAutosave) const
{
	Meta.SlotName = SlotName;
	Meta.DisplayName = ActiveDisplayName.IsEmpty() ? GetParentSlotName(SlotName) : ActiveDisplayName;
	Meta.bIsAutosave = bAutosave;
	Meta.ParentSlotName = !bAutosave ? FString() : (IsAutosavePoolSlotName(SlotName) ? ActiveSlot : GetParentSlotName(SlotName));
	Meta.SavedAtUtc = FDateTime::UtcNow();
	Meta.PlayTime = GetPlayTime();
	Meta.MapName = SessionMapName;
	Meta.GameDataVersion = Settings->GameDataVersion;
	Meta.Metadata = SessionMetadata;
}

bool USaveKitSubsystem::SaveInternal(const FString& SlotName, bool bAutosave)
{
	FString Reason;
	if (!CanSaveNowInternal(&Reason))
	{
		UE_LOG(LogSaveKit, Warning, TEXT("Save to '%s' rejected: %s"), *SlotName, *Reason);
		return false;
	}
	if (!IsValidSlotName(SlotName))
	{
		UE_LOG(LogSaveKit, Error, TEXT("Save rejected: invalid slot name '%s'"), *SlotName);
		return false;
	}

	UWorld* World = GetGameWorld();
	const bool bClient = World && World->GetNetMode() == NM_Client;
	if (bClient)
	{
		// Klient w cudzym świecie zapisuje do SWOJEJ sesji tylko rekordy bSaveOnClient.
		if (Settings->ClientSavePolicy == ESaveKitClientSavePolicy::Disabled)
		{
			UE_LOG(LogSaveKit, Log, TEXT("Save rejected: client saves disabled"));
			return false;
		}
		if (!bSessionActive)
		{
			UE_LOG(LogSaveKit, Warning, TEXT("Save rejected: client has no active session"));
			return false;
		}
	}
	else
	{
		bSessionActive = true;
	}

	const bool bCaptureWorld = World && !IsIgnoredWorld(World);
	if (!bClient)
	{
		if (bCaptureWorld)
		{
			SessionMapName = GetWorldPackageName(World);   // gra nadpisze to w OnBeforeSave (SetSessionMapName)
		}
		else
		{
			UE_LOG(LogSaveKit, Warning,
				TEXT("Save '%s': world '%s' is in Ignored Maps (or missing) - world state is NOT captured."),
				*SlotName, World ? *GetWorldPackageName(World) : TEXT("<none>"));
		}
	}

	OnBeforeSave.Broadcast(SlotName);

	TSharedRef<SaveKit::FWriteJob> Job = MakeShared<SaveKit::FWriteJob>();
	Job->bKeepBackup = Settings->bKeepBackup;
	Job->Compression = Settings->Compression;
	Job->ThumbnailWidth = Settings->ThumbnailWidth;
	Job->ThumbnailQuality = Settings->ThumbnailQuality;
	Job->ImageWrapperModule = ImageWrapperModule;
	FillSlotMeta(Job->Meta, SlotName, bAutosave);

	if (bCaptureWorld)
	{
		CaptureInto(World, Session, /*bGlobalOnly*/ bClient, nullptr);
	}
	SaveKit::CompactVersions(Session);
	SaveKit::SerializeSession(Session, Job->Body);
	UE_LOG(LogSaveKit, Log, TEXT("Save '%s': %d buckets (%s)"), *SlotName, Session.Buckets.Num(), bClient ? TEXT("client") : TEXT("host"));

	if (!bAutosave)
	{
		ActiveSlot = SlotName;
	}

	bSaveInFlight = true;
	if (ShouldCaptureThumbnail(bAutosave))
	{
		RequestThumbnail(Job);
	}
	else
	{
		LaunchWrite(Job);
	}
	return true;
}

void USaveKitSubsystem::LaunchWrite(TSharedRef<SaveKit::FWriteJob> Job)
{
	TWeakObjectPtr<USaveKitSubsystem> WeakThis(this);
	TSharedPtr<SaveKit::IStorage, ESPMode::ThreadSafe> StorageRef = Storage;
	IoTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Job, WeakThis, StorageRef]()
	{
		FString Error;
		const bool bSuccess = StorageRef->Write(*Job, Error);
		const FString SlotName = Job->Meta.SlotName;

		AsyncTask(ENamedThreads::GameThread, [WeakThis, SlotName, bSuccess, Error]()
		{
			if (USaveKitSubsystem* Self = WeakThis.Get())
			{
				Self->HandleSaveWritten(SlotName, bSuccess, Error);
			}
		});
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void USaveKitSubsystem::HandleSaveWritten(const FString& SlotName, bool bSuccess, const FString& Error)
{
	bSaveInFlight = false;
	if (bDeinitialized)
	{
		return;
	}

	if (bSuccess)
	{
		UE_LOG(LogSaveKit, Log, TEXT("Saved slot '%s'"), *SlotName);
	}
	else
	{
		UE_LOG(LogSaveKit, Error, TEXT("Saving slot '%s' failed: %s"), *SlotName, *Error);
	}
	OnSaveFinished.Broadcast(SlotName, bSuccess);
}

// ============================================================================ thumbnail

bool USaveKitSubsystem::ShouldCaptureThumbnail(bool bAutosave) const
{
	if (!Settings->bCaptureThumbnail || (bAutosave && !Settings->bThumbnailForAutosaves))
	{
		return false;
	}
	return ImageWrapperModule && !IsRunningDedicatedServer() && GEngine && GEngine->GameViewport;
}

void USaveKitSubsystem::RequestThumbnail(TSharedRef<SaveKit::FWriteJob> Job)
{
	// Zrzut powstaje przy renderze następnej klatki - zero FlushRenderingCommands, zero stalla GPU.
	PendingThumbnailJob = Job;
	ScreenshotHandle = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &ThisClass::HandleScreenshotCaptured);
	FScreenshotRequest::RequestScreenshot(/*bShowUI*/ false);

	// Okno zminimalizowane / brak renderu -> nie czekamy w nieskończoność.
	ScreenshotTimeoutTicker = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &ThisClass::HandleScreenshotTimeout), 2.0f);
}

void USaveKitSubsystem::HandleScreenshotCaptured(int32 Width, int32 Height, const TArray<FColor>& Colors)
{
	if (!PendingThumbnailJob.IsValid())
	{
		return;
	}
	PendingThumbnailJob->ThumbnailPixels = Colors;
	PendingThumbnailJob->ThumbnailSourceWidth = Width;
	PendingThumbnailJob->ThumbnailSourceHeight = Height;
	FinishThumbnailWait();
}

bool USaveKitSubsystem::HandleScreenshotTimeout(float)
{
	ScreenshotTimeoutTicker.Reset(); // ticker usunie się sam (return false)
	UE_LOG(LogSaveKit, Warning, TEXT("Thumbnail capture timed out - saving without thumbnail"));
	FinishThumbnailWait();
	return false;
}

void USaveKitSubsystem::FinishThumbnailWait()
{
	if (ScreenshotHandle.IsValid())
	{
		UGameViewportClient::OnScreenshotCaptured().Remove(ScreenshotHandle);
		ScreenshotHandle.Reset();
	}
	if (ScreenshotTimeoutTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ScreenshotTimeoutTicker);
		ScreenshotTimeoutTicker.Reset();
	}
	if (TSharedPtr<SaveKit::FWriteJob> Job = MoveTemp(PendingThumbnailJob))
	{
		PendingThumbnailJob.Reset();
		LaunchWrite(Job.ToSharedRef());
	}
}

// ============================================================================ load

bool USaveKitSubsystem::LoadGame(const FString& SlotName, ESaveKitLoadMode Mode, const FString& OpenLevelOptions)
{
	if (bSaveInFlight || bLoadInFlight)
	{
		UE_LOG(LogSaveKit, Warning, TEXT("LoadGame('%s') rejected: I/O in progress"), *SlotName);
		return false;
	}
	if (!IsValidSlotName(SlotName) || !DoesSlotExist(SlotName))
	{
		UE_LOG(LogSaveKit, Warning, TEXT("LoadGame: slot '%s' does not exist"), *SlotName);
		return false;
	}

	AbortApply();
	CancelPendingFullApply();
	bLoadInFlight = true;

	TSharedRef<SaveKit::FLoadResult> Result = MakeShared<SaveKit::FLoadResult>();
	TWeakObjectPtr<USaveKitSubsystem> WeakThis(this);
	TSharedPtr<SaveKit::IStorage, ESPMode::ThreadSafe> StorageRef = Storage;

	IoTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Result, StorageRef, WeakThis, SlotName, Mode, OpenLevelOptions]()
	{
		Result->bSuccess = StorageRef->ReadSession(SlotName, Result->Meta, Result->Data, Result->Error);
		if (Result->bSuccess)
		{
			SaveKit::SanitizeDynamicCounter(Result->Data);
		}

		AsyncTask(ENamedThreads::GameThread, [WeakThis, SlotName, Mode, OpenLevelOptions, Result]()
		{
			if (USaveKitSubsystem* Self = WeakThis.Get())
			{
				Self->HandleLoadRead(SlotName, Mode, OpenLevelOptions, Result);
			}
		});
	}, UE::Tasks::ETaskPriority::BackgroundHigh);

	return true;
}

void USaveKitSubsystem::HandleLoadRead(const FString& SlotName, ESaveKitLoadMode Mode, const FString& OpenLevelOptions, TSharedRef<SaveKit::FLoadResult> Result)
{
	bLoadInFlight = false;
	if (bDeinitialized)
	{
		return;
	}

	if (!Result->bSuccess)
	{
		UE_LOG(LogSaveKit, Error, TEXT("Loading slot '%s' failed: %s"), *SlotName, *Result->Error);
		OnSlotDataLoaded.Broadcast(SlotName, false);
		return;
	}

	const FSaveKitSlotInfo& Meta = Result->Meta;
	if (Meta.GameDataVersion > Settings->GameDataVersion)
	{
		UE_LOG(LogSaveKit, Error, TEXT("Slot '%s' saved with newer GameDataVersion %d (current %d) - refusing to load"),
			*SlotName, Meta.GameDataVersion, Settings->GameDataVersion);
		OnSlotDataLoaded.Broadcast(SlotName, false);
		return;
	}

	ResetSessionState();
	Session = MoveTemp(Result->Data);
	bSessionActive = true;

	// Następny świat (albo bieżący przy ApplyToCurrentWorld / ApplyToWorld) pochodzi z pliku -
	// tylko w nim działa bRestoreTransformOnlyOnLoad.
	bPendingWorldFromSaveFile = true;
	
	ActiveSlot = !Meta.bIsAutosave ? SlotName : (IsValidSlotName(Meta.ParentSlotName) ? Meta.ParentSlotName : FString());
	ActiveDisplayName = Meta.DisplayName;
	SessionMetadata = Meta.Metadata;
	SessionMapName = Meta.MapName;
	StartPlayTime(Meta.PlayTime);

	UE_LOG(LogSaveKit, Log, TEXT("Slot '%s' loaded (%d buckets), active slot: '%s'"), *SlotName, Session.Buckets.Num(), *ActiveSlot);
	OnSlotDataLoaded.Broadcast(SlotName, true);

	// Obiekty spoza świata (subsystemy itp.) dostają dane od razu - jeszcze przed otwarciem mapy,
	// więc BeginPlay aktorów widzi już wczytany stan. Przy przejściach między mapami nie są nakładane
	// ponownie - ich stan w pamięci jest aktualny. Po broadcaście: handler może najpierw wyczyścić obiekt.
	ApplyRegisteredObjects();

	UWorld* World = GetGameWorld();
	switch (Mode)
	{
	case ESaveKitLoadMode::OpenSavedMap:
		if (World && !Meta.MapName.IsEmpty())
		{
			bApplyOnNextMapLoad = true;
			UGameplayStatics::OpenLevel(World, FName(*Meta.MapName), /*bAbsolute*/ true, OpenLevelOptions);
			break;
		}
		// brak mapy w zapisie -> odtwórz w bieżącym świecie
		[[fallthrough]];

	case ESaveKitLoadMode::ApplyToCurrentWorld:
		if (World)
		{
			ResetWorldTracking(World);
			ScheduleFullApply(World);
		}
		break;

	case ESaveKitLoadMode::DataOnly:
	default:
		break;
	}
}

// ============================================================================ slots

bool USaveKitSubsystem::IsValidSlotName(const FString& SlotName)
{
	if (SlotName.IsEmpty() || SlotName.Len() > 64)
	{
		return false;
	}
	for (const TCHAR C : SlotName)
	{
		if (!FChar::IsAlnum(C) && C != TEXT('_') && C != TEXT('-'))
		{
			return false;
		}
	}
	return true;
}

bool USaveKitSubsystem::IsAutosaveSlotName(const FString& SlotName) const
{
	if (IsAutosavePoolSlotName(SlotName))
	{
		return true;
	}
	
	const FString& Suffix = Settings->AutosaveSuffix;
	return !Suffix.IsEmpty() && SlotName.Len() > Suffix.Len() && SlotName.EndsWith(Suffix, ESearchCase::CaseSensitive);
}

FString USaveKitSubsystem::GetParentSlotName(const FString& SlotName) const
{
	if (IsAutosavePoolSlotName(SlotName)) { return FString(); }   // rodzic siedzi w metadanych, nie w nazwie
	if (IsAutosaveSlotName(SlotName))     { return SlotName.LeftChop(Settings->AutosaveSuffix.Len()); }
	return SlotName;
}

FString USaveKitSubsystem::GetAutosaveSlotName(const FString& SlotName) const
{
	return GetParentSlotName(SlotName) + Settings->AutosaveSuffix;
}

bool USaveKitSubsystem::DoesSlotExist(const FString& SlotName) const
{
	return IsValidSlotName(SlotName) && Storage->Exists(SlotName);
}

void USaveKitSubsystem::SetPlatformUser(FPlatformUserId User)
{
	Storage->SetPlatformUser(User);
}

bool USaveKitSubsystem::GetSlotInfo(const FString& SlotName, FSaveKitSlotInfo& OutInfo) const
{
	using SaveKit::Format::EReadResult;

	OutInfo = FSaveKitSlotInfo();
	if (!IsValidSlotName(SlotName))
	{
		return false;
	}

	const EReadResult Result = Storage->ReadInfo(SlotName, OutInfo);
	if (Result == EReadResult::Missing)
	{
		return false;
	}

	OutInfo.SlotName = SlotName;
	switch (Result)
	{
	case EReadResult::Ok:          OutInfo.Status = ESaveKitSlotStatus::Ok; break;
	case EReadResult::Unsupported: OutInfo.Status = ESaveKitSlotStatus::Unsupported; break;
	default:                       OutInfo.Status = ESaveKitSlotStatus::Corrupted; break;
	}
	if (OutInfo.DisplayName.IsEmpty())
	{
		OutInfo.DisplayName = SlotName;
	}
	return true;
}

TArray<FSaveKitSlotInfo> USaveKitSubsystem::GetAllSlots(bool bIncludeAutosaves) const
{
	TArray<FString> SlotNames;
	Storage->GetSlotNames(SlotNames);

	TArray<FSaveKitSlotInfo> Result;
	Result.Reserve(SlotNames.Num());
	for (const FString& Name : SlotNames)
	{
		if (!IsValidSlotName(Name) || (!bIncludeAutosaves && IsAutosaveSlotName(Name)))
		{
			continue;
		}
		FSaveKitSlotInfo Info;
		if (GetSlotInfo(Name, Info))
		{
			Result.Add(MoveTemp(Info));
		}
	}

	Result.Sort([](const FSaveKitSlotInfo& A, const FSaveKitSlotInfo& B) { return A.SavedAtUtc > B.SavedAtUtc; });
	return Result;
}

bool USaveKitSubsystem::GetNewestSlot(FSaveKitSlotInfo& OutInfo, bool bIncludeAutosaves) const
{
	for (FSaveKitSlotInfo& Info : GetAllSlots(bIncludeAutosaves)) // posortowane od najnowszego
	{
		if (Info.Status == ESaveKitSlotStatus::Ok)
		{
			OutInfo = MoveTemp(Info);
			return true;
		}
	}
	return false;
}

bool USaveKitSubsystem::HasAnySave() const
{
	FSaveKitSlotInfo Dummy;
	return GetNewestSlot(Dummy, true);
}

bool USaveKitSubsystem::UsesAutosavePool() const
{
	return Settings->MaxAutosaveSlots > 0 && IsValidSlotName(Settings->AutosavePoolPrefix);
}

bool USaveKitSubsystem::IsAutosavePoolSlotName(const FString& SlotName) const
{
	const FString& Prefix = Settings->AutosavePoolPrefix;
	if (Prefix.IsEmpty() || SlotName.Len() <= Prefix.Len() + 1 ||
		!SlotName.StartsWith(Prefix, ESearchCase::CaseSensitive) || SlotName[Prefix.Len()] != TEXT('_'))
	{
		return false;
	}
	for (int32 i = Prefix.Len() + 1; i < SlotName.Len(); ++i)
	{
		if (!FChar::IsDigit(SlotName[i]))
		{
			return false;
		}
	}
	return true;
}

FString USaveKitSubsystem::PickAutosavePoolSlot() const
{
	const int32 Count = FMath::Max(1, Settings->MaxAutosaveSlots);
	FString Oldest;
	FDateTime OldestTime = FDateTime::MaxValue();

	for (int32 Index = 1; Index <= Count; ++Index)
	{
		const FString Name = FString::Printf(TEXT("%s_%d"), *Settings->AutosavePoolPrefix, Index);
		FSaveKitSlotInfo Info;
		if (!GetSlotInfo(Name, Info) || Info.Status != ESaveKitSlotStatus::Ok)
		{
			return Name;
		}
		if (Info.SavedAtUtc < OldestTime)
		{
			OldestTime = Info.SavedAtUtc;
			Oldest = Name;
		}
	}
	return Oldest;
}

bool USaveKitSubsystem::DeleteSlot(const FString& SlotName, bool bAlsoDeleteAutosave)
{
	if (!IsValidSlotName(SlotName))
	{
		return false;
	}
	if (bSaveInFlight)
	{
		UE_LOG(LogSaveKit, Warning, TEXT("DeleteSlot('%s') rejected: save in progress"), *SlotName);
		return false;
	}

	bool bDeleted = Storage->Delete(SlotName);
	if (bAlsoDeleteAutosave && !IsAutosaveSlotName(SlotName))
	{
		bDeleted |= Storage->Delete(GetAutosaveSlotName(SlotName));
	}

	if (ActiveSlot == GetParentSlotName(SlotName))
	{
		ActiveSlot.Reset();
	}
	return bDeleted;
}

int32 USaveKitSubsystem::DeleteInvalidSlots(bool bIncludeUnsupported)
{
	int32 Count = 0;
	for (const FSaveKitSlotInfo& Info : GetAllSlots(true))
	{
		const bool bInvalid = Info.Status == ESaveKitSlotStatus::Corrupted ||
			(bIncludeUnsupported && Info.Status == ESaveKitSlotStatus::Unsupported);
		if (bInvalid && Storage->Delete(Info.SlotName))
		{
			UE_LOG(LogSaveKit, Warning, TEXT("Deleted invalid slot '%s'"), *Info.SlotName);
			++Count;
		}
	}
	return Count;
}

UTexture2D* USaveKitSubsystem::LoadThumbnail(const FString& SlotName) const
{
	if (!IsValidSlotName(SlotName))
	{
		return nullptr;
	}

	TArray<uint8> Encoded;
	if (Storage->ReadThumbnail(SlotName, Encoded) != SaveKit::Format::EReadResult::Ok)
	{
		return nullptr;
	}
	return FImageUtils::ImportBufferAsTexture2D(Encoded);
}

FString USaveKitSubsystem::MakeUniqueSlotName(const FString& Prefix) const
{
	const FString Base = IsValidSlotName(Prefix) ? Prefix : FString(TEXT("Slot"));
	for (int32 i = 0; i < 100000; ++i)
	{
		const FString Candidate = FString::Printf(TEXT("%s_%d"), *Base, i);
		if (!IsAutosaveSlotName(Candidate) && !DoesSlotExist(Candidate) && !DoesSlotExist(GetAutosaveSlotName(Candidate)))
		{
			return Candidate;
		}
	}
	return FString::Printf(TEXT("%s_%s"), *Base, *FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

bool USaveKitSubsystem::IsDisplayNameTaken(const FString& DisplayName) const
{
	for (const FSaveKitSlotInfo& Info : GetAllSlots(false))
	{
		if (Info.DisplayName.Equals(DisplayName, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

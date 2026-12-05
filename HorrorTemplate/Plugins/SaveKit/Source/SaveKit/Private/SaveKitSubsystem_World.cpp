// Identyfikacja aktorów, zbieranie stanu, odtwarzanie świata, śledzenie streamingu i zniszczeń.

#include "SaveKitSubsystem.h"

#include "SaveKitInternal.h"
#include "SaveKitSaveable.h"
#include "SaveKitSettings.h"

#include "Components/ActorComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UnrealType.h"


// ============================================================================ identity

namespace SaveKit
{
	/** OnPostRestore na komponentach (ISaveKitSaveable) i na samym obiekcie - jak OnSaveDataLoaded. */
	void NotifyPostRestore(UObject* Object)
	{
		if (!IsValid(Object))
		{
			return;
		}
		if (AActor* Actor = Cast<AActor>(Object))
		{
			TInlineComponentArray<UActorComponent*> Components(Actor);
			for (UActorComponent* Component : Components)
			{
				if (IsValid(Component) && Component->Implements<USaveKitSaveable>())
				{
					ISaveKitSaveable::Execute_OnPostRestore(Component);
				}
			}
		}
		if (IsValid(Object) && Object->Implements<USaveKitSaveable>())
		{
			ISaveKitSaveable::Execute_OnPostRestore(Object);
		}
	}
}

bool USaveKitSubsystem::IsPlacedActor(const AActor* Actor)
{
	// Postawiony w edytorze (wczytany z pakietu levelu), a nie zespawnowany w runtime.
	return Actor->IsNetStartupActor() || Actor->HasAnyFlags(RF_WasLoaded);
}

bool USaveKitSubsystem::HasSaveableComponent(const AActor* Actor)
{
	for (const UActorComponent* Component : Actor->GetComponents())
	{
		if (Component && Component->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass()))
		{
			return true;
		}
	}
	return false;
}

FString USaveKitSubsystem::GetWorldPackageName(const UWorld* World)
{
	return World ? UWorld::RemovePIEPrefix(World->GetPackage()->GetName()) : FString();
}

FName USaveKitSubsystem::GetLevelKey(const UWorld* World, const ULevel* Level) const
{
	// World Partition: komórki są tymczasowe - wszystko należy do mapy trwałej.
	// Nazwy aktorów są w WP unikalne w obrębie całego świata.
	if (!Level || World->IsPartitionedWorld())
	{
		Level = World->PersistentLevel;
	}
	return Level ? FName(*UWorld::RemovePIEPrefix(Level->GetPackage()->GetName())) : NAME_None;
}

FName USaveKitSubsystem::AssignDynamicId(const AActor* Actor)
{
	// FName z numerem - numer siedzi w samym FName, więc nie zaśmiecamy globalnej tablicy nazw.
	const FName Id(SaveKit::DynamicIdBase(), NAME_EXTERNAL_TO_INTERNAL(++Session.NextDynamicId));
	DynamicIds.Add(FObjectKey(Actor), Id);
	return Id;
}

bool USaveKitSubsystem::IdentifyActor(AActor* Actor, FName LevelKey, bool bAssignDynamicId, bool bAllowBeingDestroyed, SaveKit::FIdentity& Out)
{
	if (!Actor || (!bAllowBeingDestroyed && (!IsValid(Actor) || Actor->IsActorBeingDestroyed())))
	{
		return false;
	}

	Out.bActorSaveable = Actor->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass());
	if (Out.bActorSaveable)
	{
		Out.Policy = ISaveKitSaveable::Execute_GetSavePolicy(Actor);
		if (Out.Policy.bExcludeFromSave)
		{
			return false;
		}
	}
	else
	{
		if (!Settings->bScanComponentsOfNonSaveableActors || !HasSaveableComponent(Actor))
		{
			return false;
		}
		Out.Policy = FSaveKitPolicy(); // kontener na komponenty
	}

	Out.bPlaced = IsPlacedActor(Actor);
	const bool bGlobal = Out.Policy.Scope == ESaveKitScope::Global;
	Out.BucketKey = bGlobal ? SaveKit::GlobalBucketKey() : LevelKey;

	if (!Out.Policy.Id.IsNone())
	{
		Out.Id = Out.Policy.Id;
	}
	else if (Out.bPlaced)
	{
		// Level-scope: nazwa aktora jest unikalna w levelu - zero formatowania, zero nowych FName.
		Out.Id = bGlobal ? FName(*FString::Printf(TEXT("%s.%s"), *LevelKey.ToString(), *Actor->GetName())) : Actor->GetFName();
	}
	else if (Out.bActorSaveable && Out.Policy.bRespawn)
	{
		if (const FName* Existing = DynamicIds.Find(FObjectKey(Actor)))
		{
			Out.Id = *Existing;
		}
		else if (bAssignDynamicId)
		{
			Out.Id = AssignDynamicId(Actor);
		}
		else
		{
			return false;
		}
	}
	else
	{
		UE_LOG(LogSaveKit, Verbose, TEXT("Skipping runtime actor %s: no Id and bRespawn=false"), *Actor->GetName());
		return false;
	}
	return true;
}

// ============================================================================ object (de)serialization

bool USaveKitSubsystem::HasSaveGameProperties(const UClass* Class)
{
	const TObjectKey<UClass> Key(Class);
	if (const bool* Cached = SaveGamePropsCache.Find(Key))
	{
		return *Cached;
	}

	bool bHas = false;
	for (TFieldIterator<FProperty> It(Class); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_SaveGame))
		{
			bHas = true;
			break;
		}
	}
	SaveGamePropsCache.Add(Key, bHas);
	return bHas;
}

void USaveKitSubsystem::WriteObject(UObject* Object, SaveKit::FObjectData& Out, int32 DataVersion)
{
	if (HasSaveGameProperties(Object->GetClass()))
	{
		FMemoryWriter Writer(Out.Properties, /*bIsPersistent*/ true);
		FObjectAndNameAsStringProxyArchive Ar(Writer, /*bLoadIfFindFails*/ false);
		Ar.ArIsSaveGame = true; // tylko UPROPERTY(SaveGame)
		Ar.ArNoDelta = true;    // zapisuj także wartości równe domyślnym
		Object->SerializeScriptProperties(Ar);
	}

	if (ISaveKitSaveable* Native = Cast<ISaveKitSaveable>(Object))
	{
		FMemoryWriter Writer(Out.Custom, true);
		FObjectAndNameAsStringProxyArchive Ar(Writer, false);
		Ar.ArIsSaveGame = true;
		Native->SerializeCustomData(Ar, DataVersion);
	}
}

void USaveKitSubsystem::ReadObject(UObject* Object, const SaveKit::FObjectData& In, const SaveKit::FVersionInfo& Version, bool bApplyVersion)
{
	if (In.Properties.Num() > 0)
	{
		FMemoryReader Reader(In.Properties, true);
		if (bApplyVersion)
		{
			Version.ApplyTo(Reader); // przed utworzeniem proxy - proxy kopiuje stan archiwum
		}
		FObjectAndNameAsStringProxyArchive Ar(Reader, /*bLoadIfFindFails*/ true);
		Ar.ArIsSaveGame = true;
		Ar.ArNoDelta = true;
		Object->SerializeScriptProperties(Ar);
		if (Ar.IsError())
		{
			UE_LOG(LogSaveKit, Warning, TEXT("Property data of %s could not be fully read"), *Object->GetName());
		}
	}

	if (In.Custom.Num() > 0)
	{
		if (ISaveKitSaveable* Native = Cast<ISaveKitSaveable>(Object))
		{
			FMemoryReader Reader(In.Custom, true);
			if (bApplyVersion)
			{
				Version.ApplyTo(Reader);
			}
			FObjectAndNameAsStringProxyArchive Ar(Reader, true);
			Ar.ArIsSaveGame = true;
			Native->SerializeCustomData(Ar, Version.GameDataVersion);
			if (Ar.IsError())
			{
				UE_LOG(LogSaveKit, Warning, TEXT("Custom data of %s could not be fully read"), *Object->GetName());
			}
		}
	}
}

int32 USaveKitSubsystem::FindOrAddCurrentVersion(FSessionData& Target)
{
	if (!CurrentVersion.IsSet())
	{
		CurrentVersion.Emplace(SaveKit::FVersionInfo::MakeCurrent(Settings->GameDataVersion));
	}
	for (int32 i = 0; i < Target.Versions.Num(); ++i)
	{
		if (Target.Versions[i].Matches(CurrentVersion.GetValue()))
		{
			return i;
		}
	}
	return Target.Versions.Add(CurrentVersion.GetValue());
}

const SaveKit::FVersionInfo& USaveKitSubsystem::ResolveVersion(const SaveKit::FActorRecord& Record, int32 CurrentVersionIndex, bool& bOutApply) const
{
	if (Record.VersionIndex != CurrentVersionIndex && Session.Versions.IsValidIndex(Record.VersionIndex))
	{
		bOutApply = true;
		return Session.Versions[Record.VersionIndex];
	}
	bOutApply = false;
	return Session.Versions[CurrentVersionIndex];
}

// ============================================================================ capture

bool USaveKitSubsystem::BuildActorRecord(AActor* Actor, const SaveKit::FIdentity& Ident, int32 VersionIndex, int32 DataVersion, SaveKit::FActorRecord& Out)
{
	Out.VersionIndex = VersionIndex;

	if (Ident.bActorSaveable)
	{
		ISaveKitSaveable::Execute_OnPreSave(Actor);
		WriteObject(Actor, Out.Data, DataVersion);
		Out.Flags |= SaveKit::ERecordFlags::ActorData;
	}

	if (Ident.Policy.bRespawn && !Ident.bPlaced)
	{
		Out.Flags |= SaveKit::ERecordFlags::Respawn;
		Out.ClassPath = Actor->GetClass()->GetPathName();
		Out.Transform = Actor->GetActorTransform();
	}

	if (Ident.Policy.bSaveTransform)
	{
		Out.Flags |= SaveKit::ERecordFlags::Transform;
		Out.Transform = Actor->GetActorTransform();
		if (Ident.Policy.bRestoreTransformOnlyOnLoad)
		{
			Out.Flags |= SaveKit::ERecordFlags::TransformOnLoadOnly;
		}
	}

	TInlineComponentArray<UActorComponent*> Components(Actor);
	for (UActorComponent* Component : Components)
	{
		if (!IsValid(Component) || !Component->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass()))
		{
			continue;
		}
		if (ISaveKitSaveable::Execute_GetSavePolicy(Component).bExcludeFromSave)
		{
			continue;
		}

		ISaveKitSaveable::Execute_OnPreSave(Component);
		SaveKit::FComponentRecord& ComponentRecord = Out.Components.AddDefaulted_GetRef();
		ComponentRecord.Name = Component->GetFName();
		WriteObject(Component, ComponentRecord.Data, DataVersion);
	}

	return Ident.bActorSaveable || Out.Components.Num() > 0;
}

void USaveKitSubsystem::CaptureInto(UWorld* World, FSessionData& Target, bool bGlobalOnly, ULevel* OnlyLevel)
{
	if (!World)
	{
		return;
	}
	// Kod gry (OnPreSave) może niszczyć aktorów - MarkDestroyed odłoży zmiany, wskaźniki na kubełki zostają ważne.
	bCapturing = true;
	if (!bGlobalOnly)
	{
		ResetWorldTrackingIfNeeded(World);
	}

	const FName GlobalKey = SaveKit::GlobalBucketKey();
	const int32 VersionIndex = FindOrAddCurrentVersion(Target);
	const int32 DataVersion = Settings->GameDataVersion;
	const bool bPartitioned = World->IsPartitionedWorld();
	const bool bFullPass = (OnlyLevel == nullptr);

	// Global: klient zawsze przebudowuje; host tylko gdy stan globalny jest "prawdziwy" (odtworzony).
	const bool bWriteGlobal = bGlobalOnly || IsGlobalAuthoritative();
	const bool bRebuildGlobal = bWriteGlobal && bFullPass;

	struct FLevelEntry
	{
		ULevel* Level;
		FName Key;
		bool bWrite;
	};
	TArray<FLevelEntry, TInlineAllocator<32>> Entries;
	bool bPersistentWritten = false;

	auto AddLevel = [&](ULevel* Level)
	{
		if (!Level || !Level->bIsVisible)
		{
			return;
		}
		const FName Key = GetLevelKey(World, Level);
		// Level jeszcze nieodtworzony = jego żywy stan to wartości domyślne -> NIE nadpisujemy zapisu.
		const bool bWrite = !bGlobalOnly && IsLevelAuthoritative(Level, Key) && !IsLevelPendingInApply(Level);
		if (bWrite)
		{
			AppliedLevels.Add(TObjectKey<ULevel>(Level));
			bPersistentWritten |= (Level == World->PersistentLevel);
		}
		if (bWrite || bWriteGlobal)
		{
			Entries.Add({ Level, Key, bWrite });
		}
	};

	if (OnlyLevel)
	{
		AddLevel(OnlyLevel);
	}
	else
	{
		for (ULevel* Level : World->GetLevels())
		{
			AddLevel(Level);
		}
	}

	// Faza 1: utwórz kubełki. Potem już nic nie dodajemy do Target.Buckets -> wskaźniki są stabilne.
	if (bWriteGlobal)
	{
		Target.Buckets.FindOrAdd(GlobalKey);
	}
	for (const FLevelEntry& Entry : Entries)
	{
		if (Entry.bWrite)
		{
			Target.Buckets.FindOrAdd(Entry.Key);
		}
	}

	struct FPass
	{
		SaveKit::FBucket* Bucket = nullptr;
		TSet<FName> Seen;
		bool bPruneAll = false;     // rekordy niewidziane = usunięte (level w całości załadowany)
		bool bPruneDynamic = false; // tylko rekordy Respawn (WP - reszta może być w niezaładowanych komórkach)
	};
	TMap<FName, FPass> Passes;

	if (bWriteGlobal)
	{
		FPass& Pass = Passes.Add(GlobalKey);
		Pass.Bucket = Target.Buckets.Find(GlobalKey);
		// Rekordy globalne ze stałym ID NIE są usuwane, gdy aktora akurat nie ma w świecie:
		// gracz coop, który wyszedł z sesji, albo globalny aktor postawiony na innej mapie
		// - ich dane muszą przetrwać. Usuwamy tylko zniszczonych aktorów odtwarzanych (bRespawn).
		Pass.bPruneAll = false;
		Pass.bPruneDynamic = bRebuildGlobal && !bGlobalOnly;
	}
	for (const FLevelEntry& Entry : Entries)
	{
		if (Entry.bWrite && !Passes.Contains(Entry.Key))
		{
			FPass& Pass = Passes.Add(Entry.Key);
			Pass.Bucket = Target.Buckets.Find(Entry.Key);
			Pass.bPruneAll = !bPartitioned;
			Pass.bPruneDynamic = !bPartitioned || bPersistentWritten;
		}
	}

	// Faza 2: aktorzy
	for (const FLevelEntry& Entry : Entries)
	{
		// Po indeksie: OnPreSave/GetSavePolicy (kod gry) może spawnować lub niszczyć aktorów.
		for (int32 ActorIndex = 0; ActorIndex < Entry.Level->Actors.Num(); ++ActorIndex)
		{
			AActor* Actor = Entry.Level->Actors[ActorIndex];
			SaveKit::FIdentity Ident;
			if (!IdentifyActor(Actor, Entry.Key, /*bAssignDynamicId*/ !bGlobalOnly, false, Ident))
			{
				continue;
			}
			if (!Entry.bWrite && Ident.BucketKey != GlobalKey)
			{
				continue;
			}

			// Klient: tylko rekordy bSaveOnClient. Reszta to świat hosta.
			if (bGlobalOnly)
			{
				if (!Ident.Policy.bSaveOnClient || Ident.BucketKey != GlobalKey)
				{
					continue;
				}
				const SaveKit::FBucket* Existing = Target.Buckets.Find(GlobalKey);
				const bool bHasRecord = Existing && Existing->Actors.Contains(Ident.Id);
				if (bHasRecord && !AppliedGlobalIds.Contains(Ident.Id) && !RestoredActors.Contains(FObjectKey(Actor)))
				{
					continue;
				}
			}
			FPass* Pass = Passes.Find(Ident.BucketKey);
			if (!Pass)
			{
				continue;
			}

			bool bDuplicate = false;
			Pass->Seen.Add(Ident.Id, &bDuplicate);
			if (bDuplicate)
			{
				UE_LOG(LogSaveKit, Warning, TEXT("Duplicate save Id '%s' (actor %s) - skipped. Give it a unique Id."),
					*Ident.Id.ToString(), *Actor->GetName());
				continue;
			}

			SaveKit::FActorRecord Record;
			if (BuildActorRecord(Actor, Ident, VersionIndex, DataVersion, Record))
			{
				Pass->Bucket->Actors.Add(Ident.Id, MoveTemp(Record));
			}
			else
			{
				Pass->Seen.Remove(Ident.Id);
			}
		}
	}

	// Faza 3: obiekty zarejestrowane ręcznie (subsystemy itp.)
	if (FPass* GlobalPass = Passes.Find(GlobalKey))
	{
		for (auto It = RegisteredObjects.CreateIterator(); It; ++It)
		{
			UObject* Object = It.Value().Get();
			if (!Object)
			{
				It.RemoveCurrent();
				continue;
			}
			const FSaveKitPolicy ObjPolicy = ISaveKitSaveable::Execute_GetSavePolicy(Object);
			if (ObjPolicy.bExcludeFromSave || (bGlobalOnly && !ObjPolicy.bSaveOnClient))
			{
				continue;
			}

			bool bDuplicate = false;
			GlobalPass->Seen.Add(It.Key(), &bDuplicate);
			if (bDuplicate)
			{
				UE_LOG(LogSaveKit, Warning, TEXT("Registered object Id '%s' collides with an actor Id"), *It.Key().ToString());
				continue;
			}

			ISaveKitSaveable::Execute_OnPreSave(Object);
			SaveKit::FActorRecord Record;
			Record.Flags = SaveKit::ERecordFlags::ActorData | SaveKit::ERecordFlags::StandaloneObject;
			Record.VersionIndex = VersionIndex;
			WriteObject(Object, Record.Data, DataVersion);
			GlobalPass->Bucket->Actors.Add(It.Key(), MoveTemp(Record));
		}
	}

	// Faza 4: sprzątanie
	for (TPair<FName, FPass>& PassPair : Passes)
	{
		FPass& Pass = PassPair.Value;
		if (!Pass.bPruneAll && !Pass.bPruneDynamic)
		{
			continue;
		}
		for (auto It = Pass.Bucket->Actors.CreateIterator(); It; ++It)
		{
			if (!Pass.Seen.Contains(It.Key()) && (Pass.bPruneAll || It.Value().HasFlag(SaveKit::ERecordFlags::Respawn)))
			{
				It.RemoveCurrent();
			}
		}
	}

	if (bFullPass)
	{
		for (auto It = DynamicIds.CreateIterator(); It; ++It)
		{
			if (!It.Key().ResolveObjectPtr())
			{
				It.RemoveCurrent();
			}
		}
	}

	if (bWriteGlobal && !bGlobalOnly)
	{
		bGlobalApplied = true;
	}

	bCapturing = false;
	if (!ApplyContext.IsValid())
	{
		FlushPendingDestroyed();
	}
}

// ============================================================================ apply

const SaveKit::FActorRecord* USaveKitSubsystem::FindRecord(FName BucketKey, FName Id) const
{
	const SaveKit::FBucket* Bucket = Session.Buckets.Find(BucketKey);
	return Bucket ? Bucket->Actors.Find(Id) : nullptr;
}

bool USaveKitSubsystem::IsRestoring() const
{
	return ApplyContext.IsValid() || PendingApplyTicker.IsValid();
}

bool USaveKitSubsystem::ApplyToWorld()
{
	UWorld* World = GetGameWorld();
	if (!World || !bSessionActive || bLoadInFlight || IsIgnoredWorld(World) || World->GetNetMode() == NM_Client)
	{
		return false;
	}
	if (bTrackingStale || TrackedWorld.Get() != World)
	{
		ResetWorldTracking(World);
	}
	ScheduleFullApply(World);
	return true;
}

bool USaveKitSubsystem::RestoreActor(AActor* Actor, bool bForce)
{
	if (!IsValid(Actor) || !bSessionActive || bLoadInFlight)
	{
		return false;
	}
	UWorld* World = Actor->GetWorld();
	if (!IsOurGameWorld(World) || IsIgnoredWorld(World))
	{
		return false;
	}

	// Może być wołane przed BeginPlay świata (np. z HandleStartingNewPlayer / SetPlayerDefaults).
	ResetWorldTrackingIfNeeded(World);
	if (bTrackingStale)
	{
		return false; // stary świat po LoadGame - dane sesji nie należą do niego
	}

	SaveKit::FIdentity Ident;
	if (!IdentifyActor(Actor, GetLevelKey(World, Actor->GetLevel()), /*bAssignDynamicId*/ false, false, Ident))
	{
		return false;
	}
	
	if (World->GetNetMode() == NM_Client && (!Ident.Policy.bSaveOnClient || Ident.BucketKey != SaveKit::GlobalBucketKey()))
	{
		return false;
	}

	const bool bGlobal = (Ident.BucketKey == SaveKit::GlobalBucketKey());
	const FObjectKey ActorKey(Actor);

	// Dane danego ID nakładamy w świecie tylko raz - np. pawn odrodzony po śmierci ich nie dostaje.
	if (!bForce && (RestoredActors.Contains(ActorKey) || (bGlobal && AppliedGlobalIds.Contains(Ident.Id))))
	{
		return false;
	}

	const int32 CurrentIndex = FindOrAddCurrentVersion(Session); // przed FindRecord - może powiększyć tablicę wersji
	const SaveKit::FActorRecord* Record = FindRecord(Ident.BucketKey, Ident.Id);
	if (!Record)
	{
		return false;
	}

	if (bGlobal)
	{
		AppliedGlobalIds.Add(Ident.Id);
	}
	
	RestoredActors.Add(ActorKey);
	ApplyActorRecord(Actor, *Record, CurrentIndex);
	SaveKit::NotifyPostRestore(Actor);
	return true;
}

bool USaveKitSubsystem::CaptureActor(AActor* Actor)
{
	if (!IsValid(Actor) || !bSessionActive || bTrackingStale || bTrackedWorldIgnored || IsRestoring())
	{
		return false;
	}
	UWorld* World = Actor->GetWorld();
	if (!IsOurGameWorld(World) || World != TrackedWorld.Get() || World->GetNetMode() == NM_Client)
	{
		return false;
	}

	SaveKit::FIdentity Ident;
	const FName LevelKey = GetLevelKey(World, Actor->GetLevel());
	if (!IdentifyActor(Actor, LevelKey, /*bAssignDynamicId*/ true, false, Ident))
	{
		return false;
	}

	const bool bGlobal = (Ident.BucketKey == SaveKit::GlobalBucketKey());

	// Nie nadpisujemy zapisu stanem, który nie został jeszcze odtworzony.
	const bool bAuthoritative = bGlobal
		? (AppliedGlobalIds.Contains(Ident.Id) || RestoredActors.Contains(FObjectKey(Actor)) || !FindRecord(Ident.BucketKey, Ident.Id))
		: IsLevelAuthoritative(Actor->GetLevel(), LevelKey);
	if (!bAuthoritative)
	{
		return false;
	}

	const int32 VersionIndex = FindOrAddCurrentVersion(Session);
	SaveKit::FActorRecord Record;

	bCapturing = true; // OnPreSave może niszczyć aktorów - MarkDestroyed odłoży zmiany
	const bool bBuilt = BuildActorRecord(Actor, Ident, VersionIndex, Settings->GameDataVersion, Record);
	bCapturing = false;

	if (bBuilt)
	{
		Session.Buckets.FindOrAdd(Ident.BucketKey).Actors.Add(Ident.Id, MoveTemp(Record));

		// Świeży stan ma zostać nałożony na następną instancję (np. gracz wróci do sesji coop).
		if (bGlobal)
		{
			AppliedGlobalIds.Remove(Ident.Id);
		}
		RestoredActors.Remove(FObjectKey(Actor));
	}

	FlushPendingDestroyed();
	return bBuilt;
}

void USaveKitSubsystem::ScheduleFullApply(UWorld* World)
{
	if (World && World->GetNetMode() == NM_Client) { return; }
	
	CancelPendingFullApply();
	PendingApplyWorld = World;
	PendingApplyTicker = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &ThisClass::TickPendingFullApply), 0.f);
}

void USaveKitSubsystem::CancelPendingFullApply()
{
	if (PendingApplyTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(PendingApplyTicker);
		PendingApplyTicker.Reset();
	}
	PendingApplyWorld.Reset();
}

bool USaveKitSubsystem::TickPendingFullApply(float)
{
	UWorld* World = PendingApplyWorld.Get();
	if (!World || World->bIsTearingDown)
	{
		PendingApplyTicker.Reset();
		PendingApplyWorld.Reset();
		return false;
	}
	if (!World->HasBegunPlay())
	{
		return true; // czekamy na BeginPlay
	}

	PendingApplyTicker.Reset();
	PendingApplyWorld.Reset();

	TArray<ULevel*, TInlineAllocator<32>> Levels;
	for (ULevel* Level : World->GetLevels())
	{
		Levels.Add(Level);
	}
	StartApply(World, Levels, /*bFullWorld*/ true);
	return false;
}

void USaveKitSubsystem::StartApply(UWorld* World, TConstArrayView<ULevel*> Levels, bool bFullWorld)
{
	if (World && World->GetNetMode() == NM_Client) { return; }
	if (bTrackingStale || TrackedWorld.Get() != World)
	{
		ResetWorldTracking(World);
	}

	const bool bNewContext = !ApplyContext.IsValid();
	if (bNewContext)
	{
		ApplyContext = MakeShared<SaveKit::FApplyContext>();
		ApplyContext->World = World;
		ApplyContext->CurrentVersionIndex = FindOrAddCurrentVersion(Session);
	}

	SaveKit::FApplyContext& Ctx = *ApplyContext;
	for (ULevel* Level : Levels)
	{
		BuildLevelItems(World, Level, Ctx);
	}
	if (bFullWorld)
	{
		BuildGlobalItems(World, Ctx);
		Ctx.bFullWorld = true;
		bGlobalApplied = true;
	}

	if (!bNewContext)
	{
		return; // dołożone do trwającego odtwarzania
	}

	if (Ctx.Items.Num() == 0 && !bFullWorld)
	{
		ApplyContext.Reset(); // streamowany level bez danych - nic do roboty
		return;
	}

	OnRestoreStarted.Broadcast();
	ApplyTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::TickApply), 0.f);
}

void USaveKitSubsystem::BuildLevelItems(UWorld* World, ULevel* Level, SaveKit::FApplyContext& Ctx)
{
	if (!Level || !Level->bIsVisible)
	{
		return;
	}
	const TObjectKey<ULevel> LevelObjKey(Level);
	if (AppliedLevels.Contains(LevelObjKey))
	{
		return;
	}
	AppliedLevels.Add(LevelObjKey);

	const FName LevelKey = GetLevelKey(World, Level);
	const FName GlobalKey = SaveKit::GlobalBucketKey();
	TSet<FName> MatchedInLevelBucket;

	// Po indeksie: GetSavePolicy (kod BP) może modyfikować listę aktorów.
	for (int32 ActorIndex = 0; ActorIndex < Level->Actors.Num(); ++ActorIndex)
	{
		AActor* Actor = Level->Actors[ActorIndex];
		SaveKit::FIdentity Ident;
		if (!IdentifyActor(Actor, LevelKey, /*bAssignDynamicId*/ false, false, Ident))
		{
			continue;
		}
		const SaveKit::FBucket* Bucket = Session.Buckets.Find(Ident.BucketKey);
		if (!Bucket)
		{
			continue;
		}

		if (Ident.bPlaced && Bucket->Destroyed.Contains(Ident.Id))
		{
			Ctx.Items.Add({ SaveKit::EApplyOp::Destroy, Actor, Level, Ident.BucketKey, Ident.Id });
			continue;
		}

		if (Bucket->Actors.Contains(Ident.Id))
		{
			// Dane nałożone już przez RestoreActor (np. gracz zalogował się przed BeginPlay) - nie dublujemy.
			if (RestoredActors.Contains(FObjectKey(Actor)) || (Ident.BucketKey == GlobalKey && AppliedGlobalIds.Contains(Ident.Id)))
			{
				if (Ident.BucketKey != GlobalKey)
				{
					MatchedInLevelBucket.Add(Ident.Id);
				}
				continue;
			}

			Ctx.Items.Add({ SaveKit::EApplyOp::Load, Actor, Level, Ident.BucketKey, Ident.Id });
			if (Ident.BucketKey == GlobalKey)
			{
				AppliedGlobalIds.Add(Ident.Id);
			}
			else
			{
				MatchedInLevelBucket.Add(Ident.Id);
			}
		}
	}

	// Aktorzy runtime do odtworzenia - żyją w levelu będącym właścicielem kubełka
	// (w WP: zawsze w levelu trwałym, nie w komórkach).
	const bool bOwnsDynamics = !World->IsPartitionedWorld() || Level == World->PersistentLevel;
	if (bOwnsDynamics)
	{
		if (const SaveKit::FBucket* Bucket = Session.Buckets.Find(LevelKey))
		{
			for (const TPair<FName, SaveKit::FActorRecord>& Pair : Bucket->Actors)
			{
				if (Pair.Value.HasFlag(SaveKit::ERecordFlags::Respawn) && !MatchedInLevelBucket.Contains(Pair.Key))
				{
					Ctx.Items.Add({ SaveKit::EApplyOp::Spawn, nullptr, Level, LevelKey, Pair.Key });
				}
			}
		}
	}
}

void USaveKitSubsystem::BuildGlobalItems(UWorld* World, SaveKit::FApplyContext& Ctx)
{
	const FName GlobalKey = SaveKit::GlobalBucketKey();
	const SaveKit::FBucket* Bucket = Session.Buckets.Find(GlobalKey);
	if (!Bucket)
	{
		return;
	}

	// Obiekty zarejestrowane (RegisterObject) NIE są tu nakładane: dostają dane raz, zaraz po LoadGame
	// (ApplyRegisteredObjects). Żyją między mapami, więc przy przejściu ich stan w pamięci jest aktualny.

	for (const TPair<FName, SaveKit::FActorRecord>& Pair : Bucket->Actors)
	{
		if (Pair.Value.HasFlag(SaveKit::ERecordFlags::Respawn) && !AppliedGlobalIds.Contains(Pair.Key))
		{
			AppliedGlobalIds.Add(Pair.Key);
			Ctx.Items.Add({ SaveKit::EApplyOp::Spawn, nullptr, World->PersistentLevel.Get(), GlobalKey, Pair.Key });
		}
	}
}

bool USaveKitSubsystem::TickApply(float)
{
	TSharedPtr<SaveKit::FApplyContext> Pin = ApplyContext; // AbortApply w trakcie nie unieważni kontekstu pod nami
	UWorld* World = Pin.IsValid() ? Pin->World.Get() : nullptr;
	if (!Pin.IsValid() || !World || World->bIsTearingDown)
	{
		ApplyTicker.Reset();
		AbortApply();
		return false;
	}

	const double Deadline = FPlatformTime::Seconds() + Settings->ApplyTimeBudgetMs / 1000.0;
	while (Pin->Next < Pin->Items.Num())
	{
		const SaveKit::FApplyItem Item = Pin->Items[Pin->Next++]; // kopia - Items może urosnąć w trakcie
		ExecuteItem(World, Item, *Pin);
		FlushPendingDestroyed();

		if (ApplyContext != Pin)
		{
			return false; // przerwane z zewnątrz (AbortApply)
		}
		if (FPlatformTime::Seconds() >= Deadline)
		{
			break;
		}
	}

	OnRestoreProgress.Broadcast(Pin->Items.Num() > 0 ? float(Pin->Next) / float(Pin->Items.Num()) : 1.f);

	if (Pin->Next >= Pin->Items.Num())
	{
		ApplyTicker.Reset();
		FinishApply();
		return false;
	}
	return true;
}

void USaveKitSubsystem::ExecuteItem(UWorld* World, const SaveKit::FApplyItem& Item, SaveKit::FApplyContext& Ctx)
{
	switch (Item.Op)
	{
	case SaveKit::EApplyOp::Destroy:
		if (AActor* Actor = Cast<AActor>(Item.Target.Get()))
		{
			Actor->Destroy();
			++Ctx.NumDestroyed;
		}
		break;

	case SaveKit::EApplyOp::Load:
	{
		AActor* Actor = Cast<AActor>(Item.Target.Get());
		const SaveKit::FActorRecord* Record = FindRecord(Item.BucketKey, Item.Id);
		if (IsValid(Actor) && Record)
		{
			ApplyActorRecord(Actor, *Record, Ctx.CurrentVersionIndex);
			Ctx.Restored.Add(Actor);
			++Ctx.NumLoaded;
		}
		else
		{
			++Ctx.NumFailed;
		}
		break;
	}

	case SaveKit::EApplyOp::LoadObject:
	{
		UObject* Object = Item.Target.Get();
		const SaveKit::FActorRecord* Record = FindRecord(Item.BucketKey, Item.Id);
		if (IsValid(Object) && Record)
		{
			bool bApplyVersion = false;
			const SaveKit::FVersionInfo& Version = ResolveVersion(*Record, Ctx.CurrentVersionIndex, bApplyVersion);
			ReadObject(Object, Record->Data, Version, bApplyVersion);
			ISaveKitSaveable::Execute_OnSaveDataLoaded(Object);
			Ctx.Restored.Add(Object);
			++Ctx.NumLoaded;
		}
		break;
	}

	case SaveKit::EApplyOp::Spawn:
	{
		const SaveKit::FActorRecord* Record = FindRecord(Item.BucketKey, Item.Id);
		ULevel* Level = Item.Level.Get();
		if (!Record || !Level || !Level->bIsVisible)
		{
			++Ctx.NumFailed;
			break;
		}

		// Kopie - BeginPlay nowego aktora może zmodyfikować sesję.
		const FString ClassPath = Record->ClassPath;
		const FTransform SpawnTransform = Record->Transform;

		UClass* Class = nullptr;
		if (const TWeakObjectPtr<UClass>* Cached = Ctx.ClassCache.Find(ClassPath))
		{
			Class = Cached->Get();
		}
		if (!Class)
		{
			Class = FSoftClassPath(ClassPath).TryLoadClass<AActor>();
			Ctx.ClassCache.Add(ClassPath, Class);
		}
		if (!Class)
		{
			UE_LOG(LogSaveKit, Warning, TEXT("Respawn failed: class '%s' not found"), *ClassPath);
			++Ctx.NumFailed;
			break;
		}

		FActorSpawnParameters Params;
		Params.OverrideLevel = Level;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AActor* Actor = World->SpawnActor<AActor>(Class, SpawnTransform, Params);
		if (!Actor)
		{
			++Ctx.NumFailed;
			break;
		}

		DynamicIds.Add(FObjectKey(Actor), Item.Id); // aktor zachowuje swoje ID w kolejnych zapisach
		if (const SaveKit::FActorRecord* Fresh = FindRecord(Item.BucketKey, Item.Id))
		{
			ApplyActorRecord(Actor, *Fresh, Ctx.CurrentVersionIndex);
		}
		Ctx.Restored.Add(Actor);
		++Ctx.NumSpawned;
		break;
	}
	}
}

void USaveKitSubsystem::ApplyActorRecord(AActor* Actor, const SaveKit::FActorRecord& Record, int32 CurrentVersionIndex)
{
	bool bApplyVersion = false;
	const SaveKit::FVersionInfo& Version = ResolveVersion(Record, CurrentVersionIndex, bApplyVersion);

	const bool bActorSaveable = Actor->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass());
	if (bActorSaveable && Record.HasFlag(SaveKit::ERecordFlags::ActorData))
	{
		ReadObject(Actor, Record.Data, Version, bApplyVersion);
	}

	TArray<UActorComponent*, TInlineAllocator<8>> LoadedComponents;
	if (Record.Components.Num() > 0)
	{
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (const SaveKit::FComponentRecord& ComponentRecord : Record.Components)
		{
			for (UActorComponent* Component : Components)
			{
				if (Component && Component->GetFName() == ComponentRecord.Name)
				{
					if (Component->GetClass()->ImplementsInterface(USaveKitSaveable::StaticClass()))
					{
						ReadObject(Component, ComponentRecord.Data, Version, bApplyVersion);
						LoadedComponents.Add(Component);
					}
					break;
				}
			}
		}
	}

	// Od tego miejsca może ruszyć kod gry (overlapy, eventy) - nie używamy już Record.
	// TransformOnLoadOnly: pozycja tylko po LoadGame, przy zwykłym przejściu między mapami zostaje PlayerStart.
	const bool bHasTransform = Record.HasFlag(SaveKit::ERecordFlags::Transform) &&
		(!Record.HasFlag(SaveKit::ERecordFlags::TransformOnLoadOnly) || bWorldFromSaveFile);
	const FTransform Transform = Record.Transform;
	if (bHasTransform)
	{
		Actor->SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
		TransformRestoredActors.Add(FObjectKey(Actor));
	}

	for (UActorComponent* Component : LoadedComponents)
	{
		if (IsValid(Component))
		{
			ISaveKitSaveable::Execute_OnSaveDataLoaded(Component);
		}
	}
	if (bActorSaveable && IsValid(Actor))
	{
		ISaveKitSaveable::Execute_OnSaveDataLoaded(Actor);
	}
}

void USaveKitSubsystem::FinishApply()
{
	TSharedPtr<SaveKit::FApplyContext> Ctx = MoveTemp(ApplyContext);
	ApplyContext.Reset();
	FlushPendingDestroyed();
	if (!Ctx.IsValid())
	{
		return;
	}
	
	const TArray<TWeakObjectPtr<UObject>> Restored = MoveTemp(Ctx->Restored);
	for (const TWeakObjectPtr<UObject>& Object : Restored)
	{
		SaveKit::NotifyPostRestore(Object.Get());
	}

	UE_LOG(LogSaveKit, Log, TEXT("Restore finished (%s): %d loaded, %d spawned, %d destroyed, %d failed"),
		Ctx->bFullWorld ? TEXT("world") : TEXT("streamed level"),
		Ctx->NumLoaded, Ctx->NumSpawned, Ctx->NumDestroyed, Ctx->NumFailed);

	OnRestoreFinished.Broadcast(Ctx->bFullWorld);
	if (Ctx->bFullWorld)
	{
		OnLoadComplete.Broadcast();
	}
}

void USaveKitSubsystem::AbortApply()
{
	if (ApplyTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ApplyTicker);
		ApplyTicker.Reset();
	}
	ApplyContext.Reset();
	FlushPendingDestroyed();
}

bool USaveKitSubsystem::IsLevelPendingInApply(const ULevel* Level) const
{
	if (!ApplyContext.IsValid())
	{
		return false;
	}
	const TArray<SaveKit::FApplyItem>& Items = ApplyContext->Items;
	for (int32 i = ApplyContext->Next; i < Items.Num(); ++i)
	{
		if (Items[i].Level.Get() == Level)
		{
			return true;
		}
	}
	return false;
}

void USaveKitSubsystem::MarkDestroyed(FName BucketKey, FName Id)
{
	if (ApplyContext.IsValid() || bCapturing)
	{
		PendingDestroyed.Emplace(BucketKey, Id); // w trakcie odtwarzania nie ruszamy map sesji
		return;
	}
	SaveKit::FBucket& Bucket = Session.Buckets.FindOrAdd(BucketKey);
	Bucket.Destroyed.Add(Id);
	Bucket.Actors.Remove(Id);
}

void USaveKitSubsystem::FlushPendingDestroyed()
{
	if (PendingDestroyed.Num() == 0)
	{
		return;
	}
	TArray<TPair<FName, FName>> Pending = MoveTemp(PendingDestroyed);
	PendingDestroyed.Reset();
	for (const TPair<FName, FName>& Entry : Pending)
	{
		SaveKit::FBucket& Bucket = Session.Buckets.FindOrAdd(Entry.Key);
		Bucket.Destroyed.Add(Entry.Value);
		Bucket.Actors.Remove(Entry.Value);
	}
}

// ============================================================================ world tracking

UWorld* USaveKitSubsystem::GetGameWorld() const
{
	const UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	return (World && World->IsGameWorld()) ? World : nullptr;
}

bool USaveKitSubsystem::IsOurGameWorld(const UWorld* World) const
{
	return World && World->IsGameWorld() && World->GetGameInstance() == GetGameInstance();
}

bool USaveKitSubsystem::IsIgnoredWorld(const UWorld* World) const
{
	if (!World)
	{
		return true;
	}
	if (IgnoredMapNames.Num() == 0)
	{
		return false;
	}
	if (World == TrackedWorld.Get())
	{
		return bTrackedWorldIgnored;
	}
	return IgnoredMapNames.Contains(FName(*GetWorldPackageName(World)));
}

void USaveKitSubsystem::ResetWorldTracking(UWorld* World)
{
	const bool bSameWorld = (TrackedWorld.Get() == World);

	TrackedWorld = World;
	AppliedLevels.Reset();
	AppliedGlobalIds.Reset();
	RestoredActors.Reset();
	TransformRestoredActors.Reset();
	bGlobalApplied = false;
	bTrackingStale = false;
	bTrackedWorldIgnored = World && IgnoredMapNames.Num() > 0 && IgnoredMapNames.Contains(FName(*GetWorldPackageName(World)));

	if (bTrackedWorldIgnored)
	{
		// Menu / mapa przejściowa seamless travel: nie zużywamy informacji "z pliku" - należy do mapy docelowej.
		bWorldFromSaveFile = false;
	}
	else
	{
		bWorldFromSaveFile = bPendingWorldFromSaveFile || (bSameWorld && bWorldFromSaveFile);
		bPendingWorldFromSaveFile = false;
	}
}

void USaveKitSubsystem::ResetWorldTrackingIfNeeded(UWorld* World)
{
	if (TrackedWorld.Get() != World)
	{
		ResetWorldTracking(World);
	}
}

bool USaveKitSubsystem::IsLevelAuthoritative(const ULevel* Level, FName LevelKey) const
{
	// Żywy stan levelu jest "prawdziwy", gdy level odtworzyliśmy albo w sesji nie ma dla niego danych.
	return !bTrackingStale && (AppliedLevels.Contains(TObjectKey<ULevel>(Level)) || !Session.Buckets.Contains(LevelKey));
}

bool USaveKitSubsystem::IsGlobalAuthoritative() const
{
	return !bTrackingStale && (bGlobalApplied || !Session.Buckets.Contains(SaveKit::GlobalBucketKey()));
}

void USaveKitSubsystem::BindWorld(UWorld* World)
{
	if (!World || BoundWorld.Get() == World)
	{
		return;
	}
	BoundWorld = World;
	// Jeden handler na świat zamiast bindowania OnDestroyed każdego aktora.
	// Ginie razem ze światem - nie trzeba go zdejmować.
	World->AddOnActorDestroyedHandler(FOnActorDestroyed::FDelegate::CreateUObject(this, &ThisClass::HandleActorDestroyed));
}

void USaveKitSubsystem::HandleWorldInitializedActors(const UWorld::FActorsInitializedParams& Params)
{
	UWorld* World = Params.World;
	if (!IsOurGameWorld(World))
	{
		return;
	}
	ResetWorldTrackingIfNeeded(World);
	BindWorld(World);

	// Zarówno tutaj, jak i w PostLoadMap: działa niezależnie od sposobu zmiany mapy
	// (OpenLevel, ServerTravel, seamless travel). Podwójne wywołanie nic nie dubluje.
	TryAutoApply(World);
}

void USaveKitSubsystem::HandlePostLoadMap(UWorld* World)
{
	if (!IsOurGameWorld(World))
	{
		return;
	}
	ResetWorldTrackingIfNeeded(World);
	BindWorld(World);
	TryAutoApply(World);
}

void USaveKitSubsystem::TryAutoApply(UWorld* World)
{
	// Ignorowana mapa (menu, mapa przejściowa) nie zużywa bApplyOnNextMapLoad - należy on do mapy docelowej.
	if (!bSessionActive || IsIgnoredWorld(World))
	{
		return;
	}
	
	if (World && World->GetNetMode() == NM_Client)
	{
		return;   // świat hosta nie dostaje danych z naszej sesji
	}

	// Odtwarzanie tego świata już zaplanowane albo trwa.
	if (PendingApplyWorld.Get() == World || (ApplyContext.IsValid() && ApplyContext->World.Get() == World))
	{
		return;
	}

	if (bApplyOnNextMapLoad || Settings->bAutoApplyOnMapLoad)
	{
		bApplyOnNextMapLoad = false;
		ScheduleFullApply(World);
	}
}

void USaveKitSubsystem::HandleLevelAdded(ULevel* Level, UWorld* World)
{
	if (!Settings->bTrackStreamingLevels || !bSessionActive || !Level || !IsOurGameWorld(World) || IsIgnoredWorld(World) || World->GetNetMode() == NM_Client)
	{
		return;
	}
	ResetWorldTrackingIfNeeded(World);

	// Przed BeginPlay / w trakcie oczekiwania na pełne odtworzenie - ono obejmie też ten level.
	if (bTrackingStale || !World->HasBegunPlay() || PendingApplyTicker.IsValid())
	{
		return;
	}
	if (AppliedLevels.Contains(TObjectKey<ULevel>(Level)))
	{
		return;
	}

	ULevel* Levels[] = { Level };
	StartApply(World, Levels, /*bFullWorld*/ false);
}

void USaveKitSubsystem::HandleLevelRemoving(ULevel* Level, UWorld* World)
{
	if (!Settings->bTrackStreamingLevels || !bSessionActive || bTrackingStale || !Level ||
		!IsOurGameWorld(World) || World != TrackedWorld.Get() || World->bIsTearingDown ||
		World->GetNetMode() == NM_Client || bTrackedWorldIgnored)
	{
		return;
	}

	// Zapamiętaj stan levelu, zanim zniknie (CaptureInto sam pominie level nieodtworzony / w trakcie odtwarzania).
	CaptureInto(World, Session, /*bGlobalOnly*/ false, Level);
	AppliedLevels.Remove(TObjectKey<ULevel>(Level));
}

void USaveKitSubsystem::HandleWorldBeginTearDown(UWorld* World)
{
	if (!IsOurGameWorld(World))
	{
		return;
	}

	CancelPendingFullApply();
	const bool bWasRestoring = ApplyContext.IsValid();
	AbortApply();

	if (Settings->bCaptureOnTravel && bSessionActive && !bTrackingStale && !bWasRestoring &&
		World == TrackedWorld.Get() && !bTrackedWorldIgnored && World->GetNetMode() != NM_Client)
	{
		CaptureInto(World, Session, /*bGlobalOnly*/ false, nullptr);
	}

	bTrackingStale = true;
	if (BoundWorld.Get() == World)
	{
		BoundWorld.Reset();
	}
}

void USaveKitSubsystem::HandleActorDestroyed(AActor* Actor)
{
	if (!Actor || !bSessionActive || bTrackingStale || bTrackedWorldIgnored)
	{
		return;
	}
	UWorld* World = Actor->GetWorld();
	if (!World || World != TrackedWorld.Get() || World->bIsTearingDown || World->GetNetMode() == NM_Client)
	{
		return;
	}

	if (!IsPlacedActor(Actor))
	{
		DynamicIds.Remove(FObjectKey(Actor)); // runtime: po prostu zniknie z kolejnego zapisu
		return;
	}

	SaveKit::FIdentity Ident;
	const FName LevelKey = GetLevelKey(World, Actor->GetLevel());
	if (IdentifyActor(Actor, LevelKey, false, /*bAllowBeingDestroyed*/ true, Ident) && Ident.bPlaced)
	{
		MarkDestroyed(Ident.BucketKey, Ident.Id);
	}
}

void USaveKitSubsystem::DeletePoolAutosavesOf(const FString& ParentSlot)
{
	if (!UsesAutosavePool() || ParentSlot.IsEmpty()) { return; }
	for (int32 Index = 1; Index <= Settings->MaxAutosaveSlots; ++Index)
	{
		const FString Name = FString::Printf(TEXT("%s_%d"), *Settings->AutosavePoolPrefix, Index);
		FSaveKitSlotInfo Info;
		if (GetSlotInfo(Name, Info) && Info.bIsAutosave && Info.ParentSlotName == ParentSlot)
		{
			Storage->Delete(Name);
		}
	}
}

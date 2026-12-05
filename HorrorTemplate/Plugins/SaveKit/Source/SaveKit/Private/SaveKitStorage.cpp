#include "SaveKitStorage.h"

#include "SaveKitSettings.h"

#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"
#include "Serialization/MemoryReader.h"

namespace SaveKit
{
	// ======================================================================== pliki (PC)

	/**
	 * Saved/<SaveDirectory>/<Slot>.sav + .bak. Zapis atomowy: .tmp -> (stary .sav -> .bak) -> .sav.
	 * Lista slotów czyta z plików tylko nagłówek (częściowy odczyt).
	 */
	class FFileStorage final : public IStorage
	{
	public:
		explicit FFileStorage(const FString& InDirectory)
			: Directory(InDirectory)
		{
			IFileManager::Get().MakeDirectory(*Directory, /*Tree*/ true);
		}

		virtual const TCHAR* GetName() const override { return TEXT("Files"); }

		virtual bool Write(FWriteJob& Job, FString& OutError) override
		{
			TArray<uint8> Bytes;
			Format::Encode(Job, Bytes, nullptr);

			IFileManager& FM = IFileManager::Get();
			const FString Path = SlotPath(Job.Meta.SlotName);
			const FString Tmp = TempPath(Path);
			const FString Bak = BackupPath(Path);
			FM.MakeDirectory(*Directory, /*Tree*/ true);

			// 1) .tmp
			{
				TUniquePtr<FArchive> Writer(FM.CreateFileWriter(*Tmp, FILEWRITE_EvenIfReadOnly));
				if (!Writer)
				{
					OutError = FString::Printf(TEXT("Cannot open %s for writing"), *Tmp);
					return false;
				}
				Writer->Serialize(Bytes.GetData(), Bytes.Num());
				if (!Writer->Close())
				{
					OutError = FString::Printf(TEXT("Write error on %s (disk full?)"), *Tmp);
					Writer.Reset();
					FM.Delete(*Tmp, false, true, true);
					return false;
				}
			}

			// 2) Rotacja: stary .sav -> .bak (rename, nie kopia)
			if (FM.FileExists(*Path))
			{
				if (Job.bKeepBackup)
				{
					if (!FM.Move(*Bak, *Path, /*bReplace*/ true, /*bEvenIfReadOnly*/ true))
					{
						UE_LOG(LogSaveKit, Warning, TEXT("Could not rotate backup for %s (non-fatal)"), *Path);
					}
				}
				else
				{
					FM.Delete(*Path, false, true, true);
				}
			}

			// 3) .tmp -> .sav
			if (!FM.Move(*Path, *Tmp, /*bReplace*/ true, /*bEvenIfReadOnly*/ true))
			{
				OutError = FString::Printf(TEXT("Cannot finalize %s"), *Path);
				// Spróbuj przywrócić poprzednią wersję, żeby slot nie zniknął.
				if (Job.bKeepBackup && !FM.FileExists(*Path) && FM.FileExists(*Bak))
				{
					FM.Copy(*Path, *Bak);
				}
				FM.Delete(*Tmp, false, true, true);
				return false;
			}
			return true;
		}

		virtual bool ReadSession(const FString& Slot, FSaveKitSlotInfo& OutMeta, FSessionData& OutData, FString& OutError) override
		{
			const FString Path = SlotPath(Slot);
			const FString Candidates[] = { Path, BackupPath(Path) };
			for (int32 i = 0; i < UE_ARRAY_COUNT(Candidates); ++i)
			{
				TArray<uint8> Body;
				FString Error = TEXT("File missing");
				FSaveKitSlotInfo Meta;

				TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Candidates[i], FILEREAD_Silent));
				if (Reader && Format::ReadFull(*Reader, Meta, Body, Error) == EReadResult::Ok && ParseSession(Body, OutData))
				{
					OutMeta = MoveTemp(Meta);
					OutMeta.bFromBackup = (i > 0);
					if (i > 0)
					{
						UE_LOG(LogSaveKit, Warning, TEXT("Primary save unreadable, recovered from backup: %s"), *Candidates[i]);
					}
					return true;
				}
				if (i == 0)
				{
					OutError = Error.IsEmpty() ? TEXT("Session parse failed") : Error;
				}
			}
			return false;
		}

		virtual EReadResult ReadInfo(const FString& Slot, FSaveKitSlotInfo& OutMeta) override
		{
			const FString Path = SlotPath(Slot);
			EReadResult Result = ReadInfoFromFile(Path, OutMeta);
			if (Result != EReadResult::Ok && Result != EReadResult::Unsupported)
			{
				FSaveKitSlotInfo BackupMeta;
				if (ReadInfoFromFile(BackupPath(Path), BackupMeta) == EReadResult::Ok)
				{
					OutMeta = MoveTemp(BackupMeta);
					OutMeta.bFromBackup = true;
					Result = EReadResult::Ok;
				}
			}
			return Result;
		}

		virtual EReadResult ReadThumbnail(const FString& Slot, TArray<uint8>& OutEncoded) override
		{
			const FString Path = SlotPath(Slot);
			EReadResult Result = ReadThumbnailFromFile(Path, OutEncoded);
			if (Result != EReadResult::Ok)
			{
				Result = ReadThumbnailFromFile(BackupPath(Path), OutEncoded);
			}
			return Result;
		}

		virtual bool Exists(const FString& Slot) override
		{
			const FString Path = SlotPath(Slot);
			IFileManager& FM = IFileManager::Get();
			return FM.FileExists(*Path) || FM.FileExists(*BackupPath(Path));
		}

		virtual bool Delete(const FString& Slot) override
		{
			IFileManager& FM = IFileManager::Get();
			const FString Path = SlotPath(Slot);
			const FString Bak = BackupPath(Path);

			const bool bExisted = FM.FileExists(*Path) || FM.FileExists(*Bak);
			FM.Delete(*Path, false, true, true);
			FM.Delete(*Bak, false, true, true);
			FM.Delete(*TempPath(Path), false, true, true);
			return bExisted && !FM.FileExists(*Path) && !FM.FileExists(*Bak);
		}

		virtual void GetSlotNames(TArray<FString>& OutSlots) override
		{
			IFileManager& FM = IFileManager::Get();
			TSet<FString> Names;

			TArray<FString> Files;
			FM.FindFiles(Files, *(Directory / TEXT("*.sav")), true, false);
			for (const FString& File : Files)
			{
				Names.Add(File.LeftChop(4)); // ".sav"
			}

			// Slot, którego .sav zniknął (crash w trakcie rotacji), ale .bak przetrwał.
			Files.Reset();
			FM.FindFiles(Files, *(Directory / TEXT("*.sav.bak")), true, false);
			for (const FString& File : Files)
			{
				Names.Add(File.LeftChop(8)); // ".sav.bak"
			}

			OutSlots = Names.Array();
		}

	private:
		FString SlotPath(const FString& Slot) const { return Directory / (Slot + TEXT(".sav")); }
		static FString BackupPath(const FString& Path) { return Path + TEXT(".bak"); }
		static FString TempPath(const FString& Path) { return Path + TEXT(".tmp"); }

		static EReadResult ReadInfoFromFile(const FString& Path, FSaveKitSlotInfo& OutMeta)
		{
			TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
			return Reader ? Format::ReadInfo(*Reader, OutMeta) : EReadResult::Missing;
		}

		static EReadResult ReadThumbnailFromFile(const FString& Path, TArray<uint8>& OutEncoded)
		{
			TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
			return Reader ? Format::ReadThumbnail(*Reader, OutEncoded) : EReadResult::Missing;
		}

		FString Directory;
	};

	// ======================================================================== system platformy (konsole)

	/**
	 * ISaveGameSystem platformy (Xbox: Connected Storage, PlayStation: SaveData; na PC: Saved/SaveGames).
	 * Każdy slot to dwa zapisy: "SK_<Slot>" (pełny) i "SKM_<Slot>" (meta-only, do listy slotów),
	 * bo systemy konsolowe nie pozwalają czytać fragmentu zapisu. Atomowość zapewnia platforma - bez .bak.
	 * Metadane są cache'owane w pamięci, żeby lista slotów nie czytała zapisów przy każdym otwarciu menu.
	 */
	class FPlatformStorage final : public IStorage
	{
	public:
		explicit FPlatformStorage(ISaveGameSystem* InSystem)
			: System(InSystem)
			, User(IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser())
		{
		}

		virtual const TCHAR* GetName() const override { return TEXT("PlatformSaveSystem"); }

		virtual void SetPlatformUser(FPlatformUserId InUser) override
		{
			FScopeLock Lock(&Mutex);
			if (User != InUser)
			{
				User = InUser;
				InfoCache.Reset(); // inny użytkownik = inne zapisy
			}
		}

		virtual bool Write(FWriteJob& Job, FString& OutError) override
		{
			const FString Slot = Job.Meta.SlotName;
			TArray<uint8> Full;
			TArray<uint8> MetaOnly;
			Format::Encode(Job, Full, &MetaOnly);

			const FPlatformUserId SaveUser = GetUser();
			if (!System->SaveGame(/*bAttemptToUseUI*/ false, *DataName(Slot), SaveUser, Full))
			{
				OutError = FString::Printf(TEXT("Platform save of '%s' failed"), *DataName(Slot));
				return false;
			}
			if (!System->SaveGame(/*bAttemptToUseUI*/ false, *MetaName(Slot), SaveUser, MetaOnly))
			{
				// Dane są zapisane - lista slotów w razie czego odczyta metadane z pełnego zapisu.
				UE_LOG(LogSaveKit, Warning, TEXT("Platform save of '%s' failed (non-fatal)"), *MetaName(Slot));
			}

			FSaveKitSlotInfo Info = Job.Meta;
			Info.SavedAtLocal = Info.SavedAtUtc + (FDateTime::Now() - FDateTime::UtcNow());
			Info.bFromBackup = false;

			FScopeLock Lock(&Mutex);
			if (User == SaveUser)
			{
				InfoCache.Add(Slot, MoveTemp(Info));
			}
			return true;
		}

		virtual bool ReadSession(const FString& Slot, FSaveKitSlotInfo& OutMeta, FSessionData& OutData, FString& OutError) override
		{
			TArray<uint8> Bytes;
			if (!Load(DataName(Slot), Bytes))
			{
				OutError = TEXT("Platform save missing");
				return false;
			}

			TArray<uint8> Body;
			FMemoryReader Reader(Bytes, /*bIsPersistent*/ true);
			if (Format::ReadFull(Reader, OutMeta, Body, OutError) != EReadResult::Ok)
			{
				return false;
			}
			if (!ParseSession(Body, OutData))
			{
				OutError = TEXT("Session parse failed");
				return false;
			}
			OutMeta.bFromBackup = false;
			return true;
		}

		virtual EReadResult ReadInfo(const FString& Slot, FSaveKitSlotInfo& OutMeta) override
		{
			{
				FScopeLock Lock(&Mutex);
				if (const FSaveKitSlotInfo* Cached = InfoCache.Find(Slot))
				{
					OutMeta = *Cached;
					return EReadResult::Ok;
				}
			}

			EReadResult Result = EReadResult::Missing;
			TArray<uint8> Bytes;
			if (Load(MetaName(Slot), Bytes))
			{
				FMemoryReader Reader(Bytes, true);
				Result = Format::ReadInfo(Reader, OutMeta);
			}
			if (Result != EReadResult::Ok && Load(DataName(Slot), Bytes))
			{
				// Brak / uszkodzone metadane - wolniej, z pełnego zapisu.
				FMemoryReader Reader(Bytes, true);
				Result = Format::ReadInfo(Reader, OutMeta);
			}

			if (Result == EReadResult::Ok)
			{
				FScopeLock Lock(&Mutex);
				InfoCache.Add(Slot, OutMeta);
			}
			return Result;
		}

		virtual EReadResult ReadThumbnail(const FString& Slot, TArray<uint8>& OutEncoded) override
		{
			TArray<uint8> Bytes;
			if (Load(MetaName(Slot), Bytes))
			{
				FMemoryReader Reader(Bytes, true);
				if (Format::ReadThumbnail(Reader, OutEncoded) == EReadResult::Ok)
				{
					return EReadResult::Ok;
				}
			}
			if (Load(DataName(Slot), Bytes))
			{
				FMemoryReader Reader(Bytes, true);
				return Format::ReadThumbnail(Reader, OutEncoded);
			}
			return EReadResult::Missing;
		}

		virtual bool Exists(const FString& Slot) override
		{
			return System->DoesSaveGameExist(*DataName(Slot), GetUser());
		}

		virtual bool Delete(const FString& Slot) override
		{
			const FPlatformUserId DeleteUser = GetUser();
			const bool bDeleted = System->DeleteGame(/*bAttemptToUseUI*/ false, *DataName(Slot), DeleteUser);
			System->DeleteGame(/*bAttemptToUseUI*/ false, *MetaName(Slot), DeleteUser);

			FScopeLock Lock(&Mutex);
			InfoCache.Remove(Slot);
			return bDeleted;
		}

		virtual void GetSlotNames(TArray<FString>& OutSlots) override
		{
			OutSlots.Reset();
			TArray<FString> Names;
			if (!System->GetSaveGameNames(Names, GetUser()))
			{
				return;
			}
			for (const FString& Name : Names)
			{
				if (Name.StartsWith(DataPrefix, ESearchCase::CaseSensitive))
				{
					OutSlots.Add(Name.RightChop(FCString::Strlen(DataPrefix)));
				}
			}
		}

	private:
		static constexpr const TCHAR* DataPrefix = TEXT("SK_");
		static constexpr const TCHAR* MetaPrefix = TEXT("SKM_");

		static FString DataName(const FString& Slot) { return DataPrefix + Slot; }
		static FString MetaName(const FString& Slot) { return MetaPrefix + Slot; }

		FPlatformUserId GetUser() const
		{
			FScopeLock Lock(&Mutex);
			return User;
		}

		bool Load(const FString& Name, TArray<uint8>& OutBytes) const
		{
			OutBytes.Reset();
			return System->LoadGame(/*bAttemptToUseUI*/ false, *Name, GetUser(), OutBytes) && OutBytes.Num() > 0;
		}

		ISaveGameSystem* System = nullptr;
		mutable FCriticalSection Mutex;
		FPlatformUserId User;
		TMap<FString, FSaveKitSlotInfo> InfoCache;
	};

	// ======================================================================== wybór

	TSharedRef<IStorage, ESPMode::ThreadSafe> CreateStorage(const USaveKitSettings& Settings)
	{
		bool bPlatform = (Settings.Storage == ESaveKitStorage::PlatformSaveSystem);
		if (Settings.Storage == ESaveKitStorage::Auto)
		{
			bPlatform = !PLATFORM_DESKTOP;   // konsole: obowiązkowo systemowy zapis platformy
		}

		if (bPlatform)
		{
			if (ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem())
			{
				return MakeShared<FPlatformStorage, ESPMode::ThreadSafe>(System);
			}
			UE_LOG(LogSaveKit, Error, TEXT("Platform save system unavailable - falling back to files."));
		}
		return MakeShared<FFileStorage, ESPMode::ThreadSafe>(FPaths::ProjectSavedDir() / Settings.SaveDirectory);
	}
}
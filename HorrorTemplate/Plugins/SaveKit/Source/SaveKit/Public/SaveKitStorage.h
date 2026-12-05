#pragma once

#include "CoreMinimal.h"
#include "SaveKitInternal.h"

class USaveKitSettings;

namespace SaveKit
{
	using Format::EReadResult;

	/**
	 * Gdzie fizycznie leżą sloty: pliki (PC) albo systemowy zapis platformy (Xbox, PlayStation).
	 * Write / ReadSession - dowolny wątek (zapis i wczytanie idą w tle). Reszta - game thread.
	 */
	class IStorage
	{
	public:
		virtual ~IStorage() = default;

		virtual const TCHAR* GetName() const = 0;

		/** Koduje i zapisuje slot Job.Meta.SlotName. Zapis atomowy - stara wersja nie ginie przy błędzie. */
		virtual bool Write(FWriteJob& Job, FString& OutError) = 0;

		/** Pełny odczyt + parsowanie sesji (z kopią zapasową, jeśli backend ją ma). */
		virtual bool ReadSession(const FString& Slot, FSaveKitSlotInfo& OutMeta, FSessionData& OutData, FString& OutError) = 0;

		/** Tylko metadane slotu - lista slotów. */
		virtual EReadResult ReadInfo(const FString& Slot, FSaveKitSlotInfo& OutMeta) = 0;

		virtual EReadResult ReadThumbnail(const FString& Slot, TArray<uint8>& OutEncoded) = 0;
		virtual bool Exists(const FString& Slot) = 0;
		virtual bool Delete(const FString& Slot) = 0;
		virtual void GetSlotNames(TArray<FString>& OutSlots) = 0;

		/** Użytkownik platformy, do którego należą zapisy (konsole). Backend plikowy ignoruje. */
		virtual void SetPlatformUser(FPlatformUserId User) {}
	};

	/** Auto: pliki na PC, systemowy zapis platformy na konsolach (patrz USaveKitSettings::Storage). */
	TSharedRef<IStorage, ESPMode::ThreadSafe> CreateStorage(const USaveKitSettings& Settings);
}
// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SaveKitTypes.h"
#include "SaveKitData.h"

class IImageWrapperModule;
class UObject;
class ULevel;
class UWorld;
class UClass;

namespace SaveKit
{
	/** Wszystko, czego potrzebuje wątek roboczy do zapisania slotu. Bez UObjectów. */
	struct FWriteJob
	{
		bool bKeepBackup = true;
		ESaveKitCompression Compression = ESaveKitCompression::Oodle;

		FSaveKitSlotInfo Meta;
		TArray<uint8> Body; // zserializowana FSessionData (nieskompresowana)

		// Miniatura (surowe piksele z viewportu - skalowanie i JPEG robimy w tle)
		TArray<FColor> ThumbnailPixels;
		int32 ThumbnailSourceWidth = 0;
		int32 ThumbnailSourceHeight = 0;
		int32 ThumbnailWidth = 384;
		int32 ThumbnailQuality = 85;
		IImageWrapperModule* ImageWrapperModule = nullptr; // załadowany na game thread w Initialize
	};

	struct FLoadResult
	{
		bool bSuccess = false;
		FSaveKitSlotInfo Meta;
		FSessionData Data;
		FString Error;
	};

	enum class EApplyOp : uint8
	{
		Load,        // nałóż rekord na istniejącego aktora
		LoadObject,  // nałóż rekord na zarejestrowany obiekt
		Destroy,     // aktor z levelu zniszczony w trakcie gry
		Spawn        // aktor runtime do odtworzenia
	};

	struct FApplyItem
	{
		EApplyOp Op = EApplyOp::Load;
		TWeakObjectPtr<UObject> Target;
		TWeakObjectPtr<ULevel> Level;
		FName BucketKey;
		FName Id;
	};

	struct FApplyContext
	{
		TWeakObjectPtr<UWorld> World;
		TArray<FApplyItem> Items;
		int32 Next = 0;
		bool bFullWorld = false;
		int32 CurrentVersionIndex = 0;

		TMap<FString, TWeakObjectPtr<UClass>> ClassCache;
		TArray<TWeakObjectPtr<UObject>> Restored;

		int32 NumLoaded = 0;
		int32 NumSpawned = 0;
		int32 NumDestroyed = 0;
		int32 NumFailed = 0;
	};

	namespace Format
	{
		enum class EReadResult : uint8
		{
			Ok,
			Missing,
			Corrupted,
			Unsupported
		};

		/**
		 * Koduje slot: [Header][Meta][Miniatura][Ciało]. Dowolny wątek. Slot = Job.Meta.SlotName.
		 * OutMetaOnly - te same bajty bez ciała (szybka lista slotów tam, gdzie nie ma częściowego odczytu).
		 */
		void Encode(FWriteJob& Job, TArray<uint8>& OutFull, TArray<uint8>* OutMetaOnly);

		/** Nagłówek + metadane - z pełnego zapisu albo z wersji meta-only. */
		EReadResult ReadInfo(FArchive& Reader, FSaveKitSlotInfo& OutMeta);

		/** Zakodowana miniatura (JPEG) - z pełnego zapisu albo z wersji meta-only. */
		EReadResult ReadThumbnail(FArchive& Reader, TArray<uint8>& OutEncoded);

		/** Metadane + ciało (zweryfikowane CRC, zdekompresowane) - tylko z pełnego zapisu. */
		EReadResult ReadFull(FArchive& Reader, FSaveKitSlotInfo& OutMeta, TArray<uint8>& OutBody, FString& OutError);
	}
}

// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Serialization/CustomVersion.h"
#include "UObject/ObjectVersion.h"
#include "SaveKitTypes.h"

/**
 * Czyste dane sesji (bez UObjectów) - można je bezpiecznie serializować na wątku roboczym.
 *
 * Model:
 *   W Buckecie: rekordy aktorów wg ID + zbiór ID zniszczonych aktorów z levelu.
 *   Komponenty są zagnieżdżone w rekordzie ownera (identyfikowane nazwą) - nie trzeba ich osobno szukać.
 */
namespace SaveKit
{
	inline FName GlobalBucketKey() { static const FName Key(TEXT("__SaveKitGlobal__")); return Key; }
	inline FName DynamicIdBase()   { static const FName Base(TEXT("SK_Dyn")); return Base; }

	namespace ERecordFlags
	{
		enum Type : uint8
		{
			None             = 0,
			ActorData        = 1 << 0, // rekord zawiera dane samego obiektu
			Respawn          = 1 << 1, // aktor runtime - spawnuj przy wczytaniu
			Transform        = 1 << 2, // przywróć transform
			StandaloneObject = 1 << 3, // obiekt zarejestrowany ręcznie (nie aktor)
			TransformOnLoadOnly = 1 << 4, // Transform nakładany tylko w świecie z LoadGame
		};
	}

	struct FObjectData
	{
		TArray<uint8> Properties; // tagowane UPROPERTY(SaveGame)
		TArray<uint8> Custom;     // ISaveKitSaveable::SerializeCustomData

		friend FArchive& operator<<(FArchive& Ar, FObjectData& D)
		{
			Ar << D.Properties;
			Ar << D.Custom;
			return Ar;
		}
	};

	struct FComponentRecord
	{
		FName Name;
		FObjectData Data;

		friend FArchive& operator<<(FArchive& Ar, FComponentRecord& R)
		{
			Ar << R.Name;
			Ar << R.Data;
			return Ar;
		}
	};

	struct FActorRecord
	{
		uint8 Flags = ERecordFlags::None;
		int32 VersionIndex = 0;          // indeks w FSessionData::Versions
		FString ClassPath;              
		FTransform Transform = FTransform::Identity; 
		FObjectData Data;                // tylko ActorData
		TArray<FComponentRecord> Components;

		bool HasFlag(uint8 Flag) const { return (Flags & Flag) != 0; }

		friend FArchive& operator<<(FArchive& Ar, FActorRecord& R)
		{
			Ar << R.Flags;
			Ar << R.VersionIndex;
			if (R.HasFlag(ERecordFlags::Respawn))
			{
				Ar << R.ClassPath;
			}
			if (R.HasFlag(ERecordFlags::Respawn) || R.HasFlag(ERecordFlags::Transform))
			{
				Ar << R.Transform;
			}
			if (R.HasFlag(ERecordFlags::ActorData))
			{
				Ar << R.Data;
			}
			Ar << R.Components;
			return Ar;
		}
	};

	struct FBucket
	{
		TMap<FName, FActorRecord> Actors;
		TSet<FName> Destroyed; // aktorzy postawieni w levelu, zniszczeni w trakcie gry

		friend FArchive& operator<<(FArchive& Ar, FBucket& B)
		{
			Ar << B.Actors;
			Ar << B.Destroyed;
			return Ar;
		}
	};

	/**
	 * Wersje silnika + gry, z którymi zapisano rekordy. Dzięki temu save przeżywa aktualizację silnika
	 * (np. 5.8 -> 5.9) - tagowane property czytamy z tymi wersjami, z którymi je zapisano.
	 */
	struct FVersionInfo
	{
		int32 GameDataVersion = 0;
		FPackageFileVersion PackageVersion;
		int32 LicenseeVersion = 0;
		FCustomVersionContainer CustomVersions;

		static FVersionInfo MakeCurrent(int32 InGameDataVersion);
		bool Matches(const FVersionInfo& Other) const;
		void ApplyTo(FArchive& Ar) const;

		friend FArchive& operator<<(FArchive& Ar, FVersionInfo& V)
		{
			Ar << V.GameDataVersion;
			Ar << V.PackageVersion.FileVersionUE4;
			Ar << V.PackageVersion.FileVersionUE5;
			Ar << V.LicenseeVersion;
			V.CustomVersions.Serialize(Ar);
			return Ar;
		}
	};

	struct FSessionData
	{
		int32 NextDynamicId = 0;
		TArray<FVersionInfo> Versions;
		TMap<FName, FBucket> Buckets;

		void Reset()
		{
			NextDynamicId = 0;
			Versions.Reset();
			Buckets.Reset();
		}

		friend FArchive& operator<<(FArchive& Ar, FSessionData& S)
		{
			Ar << S.NextDynamicId;
			Ar << S.Versions;
			Ar << S.Buckets;
			return Ar;
		}
	};

	/** Wynik identyfikacji aktora (wspólny dla zapisu i odczytu). */
	struct FIdentity
	{
		FName Id;
		FName BucketKey;
		FSaveKitPolicy Policy;
		bool bPlaced = false;
		bool bActorSaveable = false;
	};

	/** Usuwa nieużywane wpisy z tabeli wersji i przenumerowuje rekordy. */
	void CompactVersions(FSessionData& Session);
	
	void SanitizeDynamicCounter(FSessionData& Session);

	void SerializeSession(FSessionData& Session, TArray<uint8>& OutBytes);
	bool ParseSession(const TArray<uint8>& Bytes, FSessionData& OutSession);
}

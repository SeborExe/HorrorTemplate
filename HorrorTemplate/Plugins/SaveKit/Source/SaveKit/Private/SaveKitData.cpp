// MK Studios. 2026. All rights reserved.

#include "SaveKitData.h"

#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace SaveKit
{
	FVersionInfo FVersionInfo::MakeCurrent(int32 InGameDataVersion)
	{
		FVersionInfo V;
		V.GameDataVersion = InGameDataVersion;
		
		TArray<uint8> Dummy;
		FMemoryWriter Writer(Dummy);
		V.PackageVersion = Writer.UEVer();
		V.LicenseeVersion = Writer.LicenseeUEVer();
		V.CustomVersions = FCurrentCustomVersions::GetAll();
		return V;
	}

	bool FVersionInfo::Matches(const FVersionInfo& Other) const
	{
		if (GameDataVersion != Other.GameDataVersion ||
			LicenseeVersion != Other.LicenseeVersion ||
			!(PackageVersion == Other.PackageVersion))
		{
			return false;
		}

		const FCustomVersionArray& Mine = CustomVersions.GetAllVersions();
		if (Mine.Num() != Other.CustomVersions.GetAllVersions().Num())
		{
			return false;
		}

		for (const FCustomVersion& CV : Mine)
		{
			const FCustomVersion* Theirs = Other.CustomVersions.GetVersion(CV.Key);
			if (!Theirs || Theirs->Version != CV.Version)
			{
				return false;
			}
		}
		return true;
	}

	void FVersionInfo::ApplyTo(FArchive& Ar) const
	{
		Ar.SetUEVer(PackageVersion);
		Ar.SetLicenseeUEVer(LicenseeVersion);
		Ar.SetCustomVersions(CustomVersions);
	}

	void CompactVersions(FSessionData& Session)
	{
		if (Session.Versions.Num() == 0)
		{
			return;
		}

		TArray<int32> Remap;
		Remap.Init(INDEX_NONE, Session.Versions.Num());
		TArray<FVersionInfo> Compact;

		for (TPair<FName, FBucket>& BucketPair : Session.Buckets)
		{
			for (TPair<FName, FActorRecord>& RecordPair : BucketPair.Value.Actors)
			{
				int32& Index = RecordPair.Value.VersionIndex;
				if (!Session.Versions.IsValidIndex(Index))
				{
					Index = 0;
				}
				if (Remap[Index] == INDEX_NONE)
				{
					Remap[Index] = Compact.Add(MoveTemp(Session.Versions[Index]));
				}
				Index = Remap[Index];
			}
		}

		Session.Versions = MoveTemp(Compact);
	}

	void SanitizeDynamicCounter(FSessionData& Session)
	{
		const FName Base = DynamicIdBase();
		int32 MaxId = FMath::Max(0, Session.NextDynamicId);

		for (const TPair<FName, FBucket>& BucketPair : Session.Buckets)
		{
			for (const TPair<FName, FActorRecord>& RecordPair : BucketPair.Value.Actors)
			{
				const FName& Id = RecordPair.Key;
				if (Id.GetNumber() != NAME_NO_NUMBER_INTERNAL && Id.IsEqual(Base, ENameCase::IgnoreCase, /*bCompareNumber*/ false))
				{
					MaxId = FMath::Max(MaxId, NAME_INTERNAL_TO_EXTERNAL(Id.GetNumber()));
				}
			}
		}

		Session.NextDynamicId = MaxId;
	}

	void SerializeSession(FSessionData& Session, TArray<uint8>& OutBytes)
	{
		OutBytes.Reset();
		FMemoryWriter Writer(OutBytes, /*bIsPersistent*/ true);
		Writer << Session;
	}

	bool ParseSession(const TArray<uint8>& Bytes, FSessionData& OutSession)
	{
		OutSession.Reset();
		FMemoryReader Reader(Bytes, /*bIsPersistent*/ true);
		Reader << OutSession;

		if (Reader.IsError() || !Reader.AtEnd())
		{
			OutSession.Reset();
			return false;
		}
		return true;
	}
}

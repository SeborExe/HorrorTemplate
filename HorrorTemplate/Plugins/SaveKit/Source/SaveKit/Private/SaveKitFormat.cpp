#include "SaveKitInternal.h"

#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

/*
 * Format zapisu (little-endian) - niezależny od tego, gdzie bajty są przechowywane (SaveKitStorage):
 *
 *   [Header 32 B][Meta][Thumbnail JPEG][Body (opcjonalnie skompresowane)]
 *
 * Meta jest małe i ma własne CRC -> lista slotów czyta tylko nagłówek + meta.
 * Rozmiar musi zgadzać się co do bajtu -> ucięty zapis wykrywamy bez czytania ciała.
 * "Meta-only" = te same bajty bez ciała (dla systemów zapisu bez częściowego odczytu, np. konsole).
 */
namespace SaveKit::Format
{
	static constexpr uint32 FileMagic     = 0x544B5653; // "SVKT"
	static constexpr uint16 FormatVersion = 1;
	static constexpr int64  HeaderSize    = 32;
	static constexpr uint32 MaxSection    = 1u << 30; // 1 GB na sekcję

	struct FHeader
	{
		uint32 Magic = 0;
		uint16 Format = 0;
		uint8  Compression = 0;
		uint8  Reserved = 0;
		uint32 MetaSize = 0;
		uint32 MetaCrc = 0;
		uint32 ThumbSize = 0;
		uint32 BodyRawSize = 0;
		uint32 BodyStoredSize = 0;
		uint32 BodyCrc = 0;
	};

	static void SerializeHeader(FArchive& Ar, FHeader& H)
	{
		Ar << H.Magic;
		Ar << H.Format;
		Ar << H.Compression;
		Ar << H.Reserved;
		Ar << H.MetaSize;
		Ar << H.MetaCrc;
		Ar << H.ThumbSize;
		Ar << H.BodyRawSize;
		Ar << H.BodyStoredSize;
		Ar << H.BodyCrc;
	}

	static void SerializeMeta(FArchive& Ar, FSaveKitSlotInfo& M)
	{
		Ar << M.DisplayName;
		Ar << M.ParentSlotName;
		Ar << M.bIsAutosave;
		Ar << M.SavedAtUtc;
		Ar << M.PlayTime;
		Ar << M.MapName;
		Ar << M.GameDataVersion;
		Ar << M.bHasThumbnail;
		Ar << M.Metadata;
	}

	static FName CompressionFormat(uint8 Compression)
	{
		switch (static_cast<ESaveKitCompression>(Compression))
		{
		case ESaveKitCompression::Oodle: return NAME_Oodle;
		case ESaveKitCompression::Zlib:  return NAME_Zlib;
		default:                         return NAME_None;
		}
	}

	static void Downscale(const TArray<FColor>& Src, int32 SrcW, int32 SrcH, TArray<FColor>& Dst, int32 DstW, int32 DstH)
	{
		Dst.SetNumUninitialized(DstW * DstH);
		for (int32 Y = 0; Y < DstH; ++Y)
		{
			const int32 Y0 = static_cast<int32>(static_cast<int64>(Y) * SrcH / DstH);
			const int32 Y1 = FMath::Max(Y0 + 1, static_cast<int32>(static_cast<int64>(Y + 1) * SrcH / DstH));
			for (int32 X = 0; X < DstW; ++X)
			{
				const int32 X0 = static_cast<int32>(static_cast<int64>(X) * SrcW / DstW);
				const int32 X1 = FMath::Max(X0 + 1, static_cast<int32>(static_cast<int64>(X + 1) * SrcW / DstW));

				uint32 R = 0, G = 0, B = 0, N = 0;
				for (int32 SY = Y0; SY < Y1; ++SY)
				{
					const FColor* Row = Src.GetData() + static_cast<int64>(SY) * SrcW;
					for (int32 SX = X0; SX < X1; ++SX)
					{
						R += Row[SX].R; G += Row[SX].G; B += Row[SX].B; ++N;
					}
				}
				Dst[Y * DstW + X] = FColor(uint8(R / N), uint8(G / N), uint8(B / N), 255);
			}
		}
	}
	
	static TArray<uint8> EncodeThumbnail(const FWriteJob& Job)
	{
		const int32 SrcW = Job.ThumbnailSourceWidth;
		const int32 SrcH = Job.ThumbnailSourceHeight;
		if (!Job.ImageWrapperModule || SrcW <= 0 || SrcH <= 0 || Job.ThumbnailPixels.Num() != SrcW * SrcH)
		{
			return {};
		}

		const int32 DstW = FMath::Clamp(Job.ThumbnailWidth, 16, SrcW);
		const int32 DstH = FMath::Max(1, static_cast<int32>(static_cast<int64>(SrcH) * DstW / SrcW));

		TArray<FColor> Scaled;
		Downscale(Job.ThumbnailPixels, SrcW, SrcH, Scaled, DstW, DstH);

		TSharedPtr<IImageWrapper> Wrapper = Job.ImageWrapperModule->CreateImageWrapper(EImageFormat::JPEG);
		if (!Wrapper.IsValid() ||
			!Wrapper->SetRaw(Scaled.GetData(), Scaled.Num() * sizeof(FColor), DstW, DstH, ERGBFormat::BGRA, 8))
		{
			return {};
		}

		const TArray64<uint8> Encoded = Wrapper->GetCompressed(FMath::Clamp(Job.ThumbnailQuality, 1, 100));
		if (Encoded.Num() <= 0 || Encoded.Num() > MaxSection)
		{
			return {};
		}
		return TArray<uint8>(Encoded.GetData(), static_cast<int32>(Encoded.Num()));
	}

	static void WriteBytes(FArchive& Ar, const TArray<uint8>& Data)
	{
		if (Data.Num() > 0)
		{
			Ar.Serialize(const_cast<uint8*>(Data.GetData()), Data.Num());
		}
	}

	void Encode(FWriteJob& Job, TArray<uint8>& OutFull, TArray<uint8>* OutMetaOnly)
	{
		// 1) Miniatura (skalowanie + JPEG - poza game threadem)
		const TArray<uint8> ThumbBytes = EncodeThumbnail(Job);
		Job.ThumbnailPixels.Empty();
		Job.Meta.bHasThumbnail = ThumbBytes.Num() > 0;

		// 2) Meta
		TArray<uint8> MetaBytes;
		{
			FMemoryWriter MetaWriter(MetaBytes, true);
			SerializeMeta(MetaWriter, Job.Meta);
		}

		// 3) Ciało - kompresja (fallback na surowe, jeśli nie zyskujemy)
		FHeader Header;
		Header.Magic = FileMagic;
		Header.Format = FormatVersion;
		Header.MetaSize = static_cast<uint32>(MetaBytes.Num());
		Header.MetaCrc = FCrc::MemCrc32(MetaBytes.GetData(), MetaBytes.Num());
		Header.ThumbSize = static_cast<uint32>(ThumbBytes.Num());
		Header.BodyRawSize = static_cast<uint32>(Job.Body.Num());

		const TArray<uint8>* StoredBody = &Job.Body;
		TArray<uint8> Compressed;

		const FName CompressionName = CompressionFormat(static_cast<uint8>(Job.Compression));
		if (!CompressionName.IsNone() && Job.Body.Num() > 256)
		{
			int32 CompressedSize = FCompression::CompressMemoryBound(CompressionName, Job.Body.Num());
			Compressed.SetNumUninitialized(CompressedSize);
			if (FCompression::CompressMemory(CompressionName, Compressed.GetData(), CompressedSize, Job.Body.GetData(), Job.Body.Num())
				&& CompressedSize < Job.Body.Num())
			{
				Compressed.SetNum(CompressedSize, EAllowShrinking::No);
				StoredBody = &Compressed;
				Header.Compression = static_cast<uint8>(Job.Compression);
			}
		}

		Header.BodyStoredSize = static_cast<uint32>(StoredBody->Num());
		Header.BodyCrc = FCrc::MemCrc32(StoredBody->GetData(), StoredBody->Num());

		// 4) Bajty: pełny zapis i (opcjonalnie) to samo bez ciała
		OutFull.Reset(HeaderSize + MetaBytes.Num() + ThumbBytes.Num() + StoredBody->Num());
		{
			FMemoryWriter Writer(OutFull, true);
			SerializeHeader(Writer, Header);
			WriteBytes(Writer, MetaBytes);
			WriteBytes(Writer, ThumbBytes);
			WriteBytes(Writer, *StoredBody);
		}
		if (OutMetaOnly)
		{
			OutMetaOnly->Reset();
			FMemoryWriter Writer(*OutMetaOnly, true);
			SerializeHeader(Writer, Header);
			WriteBytes(Writer, MetaBytes);
			WriteBytes(Writer, ThumbBytes);
		}
	}

	// ------------------------------------------------------------------ decode

	static EReadResult ReadHeaderAndMeta(FArchive& Reader, bool bRequireBody, FHeader& OutHeader, FSaveKitSlotInfo& OutMeta)
	{
		const int64 TotalSize = Reader.TotalSize();
		if (TotalSize < HeaderSize)
		{
			return EReadResult::Corrupted;
		}

		SerializeHeader(Reader, OutHeader);
		if (Reader.IsError() || OutHeader.Magic != FileMagic || OutHeader.Format == 0)
		{
			return EReadResult::Corrupted;
		}
		if (OutHeader.Format > FormatVersion || OutHeader.Compression > static_cast<uint8>(ESaveKitCompression::Zlib))
		{
			return EReadResult::Unsupported;
		}
		if (OutHeader.MetaSize > MaxSection || OutHeader.ThumbSize > MaxSection ||
			OutHeader.BodyStoredSize > MaxSection || OutHeader.BodyRawSize > MaxSection)
		{
			return EReadResult::Corrupted;
		}

		// Pełny zapis albo (jeśli ciało niewymagane) wersja "meta-only".
		const int64 WithoutBody = HeaderSize + int64(OutHeader.MetaSize) + int64(OutHeader.ThumbSize);
		const int64 Full = WithoutBody + int64(OutHeader.BodyStoredSize);
		if (TotalSize != Full && (bRequireBody || TotalSize != WithoutBody))
		{
			return EReadResult::Corrupted; // ucięty albo doklejony
		}

		TArray<uint8> MetaBytes;
		MetaBytes.SetNumUninitialized(OutHeader.MetaSize);
		Reader.Serialize(MetaBytes.GetData(), MetaBytes.Num());
		if (Reader.IsError() || FCrc::MemCrc32(MetaBytes.GetData(), MetaBytes.Num()) != OutHeader.MetaCrc)
		{
			return EReadResult::Corrupted;
		}

		FMemoryReader MetaReader(MetaBytes, true);
		SerializeMeta(MetaReader, OutMeta);
		if (MetaReader.IsError())
		{
			return EReadResult::Corrupted;
		}

		OutMeta.SavedAtLocal = OutMeta.SavedAtUtc + (FDateTime::Now() - FDateTime::UtcNow());
		return EReadResult::Ok;
	}

	EReadResult ReadInfo(FArchive& Reader, FSaveKitSlotInfo& OutMeta)
	{
		FHeader Header;
		return ReadHeaderAndMeta(Reader, /*bRequireBody*/ false, Header, OutMeta);
	}

	EReadResult ReadThumbnail(FArchive& Reader, TArray<uint8>& OutEncoded)
	{
		OutEncoded.Reset();

		FHeader Header;
		FSaveKitSlotInfo Meta;
		const EReadResult Result = ReadHeaderAndMeta(Reader, /*bRequireBody*/ false, Header, Meta);
		if (Result != EReadResult::Ok || Header.ThumbSize == 0)
		{
			return Result == EReadResult::Ok ? EReadResult::Missing : Result;
		}

		OutEncoded.SetNumUninitialized(Header.ThumbSize);
		Reader.Serialize(OutEncoded.GetData(), OutEncoded.Num());
		return Reader.IsError() ? EReadResult::Corrupted : EReadResult::Ok;
	}

	EReadResult ReadFull(FArchive& Reader, FSaveKitSlotInfo& OutMeta, TArray<uint8>& OutBody, FString& OutError)
	{
		OutBody.Reset();

		FHeader Header;
		const EReadResult HeaderResult = ReadHeaderAndMeta(Reader, /*bRequireBody*/ true, Header, OutMeta);
		if (HeaderResult != EReadResult::Ok)
		{
			OutError = TEXT("Bad header/meta");
			return HeaderResult;
		}

		Reader.Seek(HeaderSize + int64(Header.MetaSize) + int64(Header.ThumbSize));

		TArray<uint8> Stored;
		Stored.SetNumUninitialized(Header.BodyStoredSize);
		Reader.Serialize(Stored.GetData(), Stored.Num());
		if (Reader.IsError() || FCrc::MemCrc32(Stored.GetData(), Stored.Num()) != Header.BodyCrc)
		{
			OutError = TEXT("Body CRC mismatch");
			return EReadResult::Corrupted;
		}

		const FName CompressionName = CompressionFormat(Header.Compression);
		if (CompressionName.IsNone())
		{
			if (Stored.Num() != static_cast<int32>(Header.BodyRawSize))
			{
				OutError = TEXT("Body size mismatch");
				return EReadResult::Corrupted;
			}
			OutBody = MoveTemp(Stored);
			return EReadResult::Ok;
		}

		OutBody.SetNumUninitialized(Header.BodyRawSize);
		if (!FCompression::UncompressMemory(CompressionName, OutBody.GetData(), OutBody.Num(), Stored.GetData(), Stored.Num()))
		{
			OutBody.Reset();
			OutError = TEXT("Decompression failed");
			return EReadResult::Corrupted;
		}
		return EReadResult::Ok;
	}
}
// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorDifficulty.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SaveKitSubsystem.h"
#include "HorrorTemplate.h"

#define LOCTEXT_NAMESPACE "HorrorDifficulty"

const FName UHorrorDifficultySubsystem::MetadataKey(TEXT("Difficulty"));

void UHorrorDifficultySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (USaveKitSubsystem* SaveKit = Collection.InitializeDependency<USaveKitSubsystem>())
	{
		SaveKit->OnBeforeSave.AddUniqueDynamic(this, &UHorrorDifficultySubsystem::HandleBeforeSave);
		SaveKit->OnSlotDataLoaded.AddUniqueDynamic(this, &UHorrorDifficultySubsystem::HandleSlotDataLoaded);
	}
}

void UHorrorDifficultySubsystem::Deinitialize()
{
	const UGameInstance* GameInstance = GetGameInstance();
	if (USaveKitSubsystem* SaveKit = GameInstance ? GameInstance->GetSubsystem<USaveKitSubsystem>() : nullptr)
	{
		SaveKit->OnBeforeSave.RemoveDynamic(this, &UHorrorDifficultySubsystem::HandleBeforeSave);
		SaveKit->OnSlotDataLoaded.RemoveDynamic(this, &UHorrorDifficultySubsystem::HandleSlotDataLoaded);
	}

	Super::Deinitialize();
}

UHorrorDifficultySubsystem* UHorrorDifficultySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UHorrorDifficultySubsystem>() : nullptr;
}

void UHorrorDifficultySubsystem::SetDifficulty(EHorrorDifficulty NewDifficulty)
{
	const bool bChanged = Difficulty != NewDifficulty;
	Difficulty = NewDifficulty;

	WriteToSession();

	if (bChanged)
	{
		UE_LOG(LogHorrorTemplate, Log, TEXT("Difficulty: %s"), *GetDifficultyDisplayName(Difficulty).ToString());
		OnDifficultyChanged.Broadcast(Difficulty);
	}
}

FText UHorrorDifficultySubsystem::GetDifficultyDisplayName(EHorrorDifficulty InDifficulty)
{
	return StaticEnum<EHorrorDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(InDifficulty));
}

bool UHorrorDifficultySubsystem::ParseDifficulty(const FString& Text, EHorrorDifficulty& OutDifficulty)
{
	const int64 Value = StaticEnum<EHorrorDifficulty>()->GetValueByNameString(Text);
	if (Value == INDEX_NONE)
	{
		return false;
	}

	OutDifficulty = static_cast<EHorrorDifficulty>(Value);
	return true;
}

void UHorrorDifficultySubsystem::WriteToSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	USaveKitSubsystem* SaveKit = GameInstance ? GameInstance->GetSubsystem<USaveKitSubsystem>() : nullptr;
	if (SaveKit && SaveKit->HasActiveSession())
	{
		// the short name ("Hard"), read back by ParseDifficulty
		SaveKit->SetSessionMetadata(MetadataKey, StaticEnum<EHorrorDifficulty>()->GetNameStringByValue(static_cast<int64>(Difficulty)));
	}
}

void UHorrorDifficultySubsystem::HandleBeforeSave(const FString& SlotName)
{
	// also covers a session SaveKit started without New Game (a level played directly)
	WriteToSession();
}

void UHorrorDifficultySubsystem::HandleSlotDataLoaded(const FString& SlotName, bool bSuccess)
{
	if (!bSuccess)
	{
		return;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	const USaveKitSubsystem* SaveKit = GameInstance ? GameInstance->GetSubsystem<USaveKitSubsystem>() : nullptr;

	// saves from before difficulty existed: Normal
	EHorrorDifficulty Loaded = EHorrorDifficulty::Normal;
	FString Text;
	if (SaveKit && SaveKit->GetSessionMetadata(MetadataKey, Text))
	{
		ParseDifficulty(Text, Loaded);
	}

	SetDifficulty(Loaded);
}

#undef LOCTEXT_NAMESPACE

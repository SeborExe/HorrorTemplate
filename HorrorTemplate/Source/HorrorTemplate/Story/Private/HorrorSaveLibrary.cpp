// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorSaveLibrary.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SaveKitSubsystem.h"
#include "SaveKitTypes.h"
#include "HorrorTemplate.h"

namespace HorrorSavePrivate
{
	static bool SaveToSlot(const UObject* WorldContextObject, const FString& SlotName)
	{
		USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(WorldContextObject);
		if (!SaveKit || !SaveKit->HasActiveSession())
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Save: no active save session."));
			return false;
		}

		// empty slot name = the session's slot
		const bool bStarted = SaveKit->SaveGame(SlotName);
		if (!bStarted)
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Save: could not start (restore or another save in progress?)."));
		}
		return bStarted;
	}

	static bool LoadFromSlot(const UObject* WorldContextObject, FString SlotName)
	{
		USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(WorldContextObject);
		if (!SaveKit)
		{
			return false;
		}

		if (SlotName.IsEmpty())
		{
			SlotName = SaveKit->GetActiveSlot();
		}

		if (SlotName.IsEmpty() || !SaveKit->DoesSlotExist(SlotName))
		{
			FSaveKitSlotInfo Newest;
			if (!SaveKit->GetNewestSlot(Newest, /*bIncludeAutosaves*/ true))
			{
				UE_LOG(LogHorrorTemplate, Warning, TEXT("Load: there is no save to load."));
				return false;
			}
			SlotName = Newest.SlotName;
		}

		return SaveKit->LoadGame(SlotName, ESaveKitLoadMode::OpenSavedMap);
	}
}

bool UHorrorSaveLibrary::QuickSave(const UObject* WorldContextObject)
{
	return HorrorSavePrivate::SaveToSlot(WorldContextObject, FString());
}

bool UHorrorSaveLibrary::QuickLoad(const UObject* WorldContextObject)
{
	return HorrorSavePrivate::LoadFromSlot(WorldContextObject, FString());
}

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorldAndArgs GHorrorSaveCommand(
	TEXT("Horror.Save"),
	TEXT("Horror.Save [Slot] - saves the game (default: the session's slot)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		HorrorSavePrivate::SaveToSlot(World, Args.IsValidIndex(0) ? Args[0] : FString());
	}));

static FAutoConsoleCommandWithWorldAndArgs GHorrorLoadCommand(
	TEXT("Horror.Load"),
	TEXT("Horror.Load [Slot] - loads a save and reopens its map (default: the session's slot, else the newest save)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		HorrorSavePrivate::LoadFromSlot(World, Args.IsValidIndex(0) ? Args[0] : FString());
	}));

#endif

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HorrorDifficulty.generated.h"

/** Difficulty of a playthrough: chosen on New Game, kept in the save */
UENUM(BlueprintType)
enum class EHorrorDifficulty : uint8
{
	/** Enemies one intelligence level lower (not below Super Stupid) */
	Easy,
	/** Enemies as set in the level / Blueprint */
	Normal,
	/** Enemies one intelligence level higher (not above Genius) */
	Hard
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorDifficultyChangedSignature, EHorrorDifficulty, NewDifficulty);

/**
 *  Holds the difficulty of the current playthrough (Game Instance: survives level changes).
 *  Set by UHorrorGameFlowLibrary::StartNewGame; stored in the SaveKit session metadata (key "Difficulty") on
 *  every save and read back when a save is loaded (Continue, Game Over reload) - before the saved map opens,
 *  so enemies see it in BeginPlay. A level played directly in the editor starts at Normal.
 *  What it changes: AStalkerCharacter::GetEffectiveIntelligence (preset ±1; None = hand-set values stay).
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorDifficultySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The subsystem of the context's game instance (null outside a game, e.g. in the editor) */
	static UHorrorDifficultySubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Difficulty")
	EHorrorDifficulty GetDifficulty() const { return Difficulty; }

	/** Changes the difficulty now (enemies re-apply their intelligence) and writes it into the save session */
	UFUNCTION(BlueprintCallable, Category = "Difficulty")
	void SetDifficulty(EHorrorDifficulty NewDifficulty);

	/** The difficulty changed (New Game, a loaded save, Set Difficulty) */
	UPROPERTY(BlueprintAssignable, Category = "Difficulty")
	FHorrorDifficultyChangedSignature OnDifficultyChanged;

	/** Display name ("Easy", "Normal", "Hard") */
	UFUNCTION(BlueprintPure, Category = "Difficulty")
	static FText GetDifficultyDisplayName(EHorrorDifficulty InDifficulty);

	/** Difficulty stored in a save's metadata (FSaveKitSlotInfo::Metadata); false when the save has none */
	static bool ParseDifficulty(const FString& Text, EHorrorDifficulty& OutDifficulty);

	/** SaveKit session metadata key */
	static const FName MetadataKey;

private:

	EHorrorDifficulty Difficulty = EHorrorDifficulty::Normal;

	void WriteToSession() const;

	UFUNCTION()
	void HandleBeforeSave(const FString& SlotName);

	UFUNCTION()
	void HandleSlotDataLoaded(const FString& SlotName, bool bSuccess);
};

// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "QuestSystemTypes.h"
#include "QuestSettings.generated.h"

class UQuestDatabase;

/** Project Settings > Plugins > Quest System. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Quest System"))
class QUESTSYSTEM_API UQuestSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Quests available to every quest manager that has no Database Override. */
	UPROPERTY(EditAnywhere, Config, Category = "Quests")
	TSoftObjectPtr<UQuestDatabase> QuestDatabase;

	/** Where UQuestFunctionLibrary::GetQuestManager looks for the component first (it falls back to the others). */
	UPROPERTY(EditAnywhere, Config, Category = "Quests")
	EQuestManagerLocation ManagerLocation = EQuestManagerLocation::GameState;

	/** Log every event, objective change and granted tag (LogQuestSystem, Log verbosity). */
	UPROPERTY(EditAnywhere, Config, Category = "Debug")
	bool bVerboseLogging = false;

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	/** Loads (synchronously, once) and returns the default database. */
	UQuestDatabase* GetQuestDatabase() const;
};

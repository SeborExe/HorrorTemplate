// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "QuestDatabase.generated.h"

class UQuestDefinition;

/**
 * List of every quest the game knows about. Needed for StartQuestByTag, auto-start quests, loading saves and
 * resolving quests on clients. Set the default one in Project Settings > Plugins > Quest System.
 */
UCLASS(BlueprintType)
class QUESTSYSTEM_API UQuestDatabase : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quests")
	TArray<TObjectPtr<UQuestDefinition>> Quests;

	UFUNCTION(BlueprintPure, Category = "Quest")
	UQuestDefinition* FindQuest(FGameplayTag QuestTag) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

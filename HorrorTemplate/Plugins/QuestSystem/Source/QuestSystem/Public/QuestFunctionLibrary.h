// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QuestSystemTypes.h"
#include "QuestFunctionLibrary.generated.h"

class AActor;
class UQuestManagerComponent;

/** One-node access to the quest system from anywhere. */
UCLASS()
class QUESTSYSTEM_API UQuestFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Finds the quest manager. With Manager Location = PlayerState / PlayerController, ForActor (a pawn, controller or
	 * player state) picks the player; without it the first local player is used. Falls back to the other locations.
	 */
	UFUNCTION(BlueprintPure, Category = "Quest", meta = (WorldContext = "WorldContextObject"))
	static UQuestManagerComponent* GetQuestManager(const UObject* WorldContextObject, AActor* ForActor = nullptr);

	/**
	 * Reports a quest event to the right manager (resolved from Instigator). Server only; returns true if any objective
	 * progressed.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Quest", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "ContextTags"))
	static bool ReportQuestEvent(const UObject* WorldContextObject, FGameplayTag EventTag, const FGameplayTagContainer& ContextTags, int32 Amount = 1, AActor* Instigator = nullptr);

	/** C++ convenience: UQuestFunctionLibrary::ReportEvent(this, FQuestEvent(MyTag)). Event.Instigator picks the player. */
	static bool ReportEvent(const UObject* WorldContextObject, const FQuestEvent& Event);

	UFUNCTION(BlueprintPure, Category = "Quest", meta = (WorldContext = "WorldContextObject"))
	static bool HasGrantedQuestTag(const UObject* WorldContextObject, FGameplayTag Tag, AActor* ForActor = nullptr);

	/** "3 / 5" style text for an objective view (empty for single-step objectives). */
	UFUNCTION(BlueprintPure, Category = "Quest")
	static FText GetObjectiveProgressText(const FQuestObjectiveView& Objective);
};

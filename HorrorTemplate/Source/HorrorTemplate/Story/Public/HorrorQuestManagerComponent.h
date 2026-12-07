// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "QuestManagerComponent.h"
#include "SaveKitSaveable.h"
#include "Engine/TimerHandle.h"
#include "HorrorQuestManagerComponent.generated.h"

/**
 *  The game's quest log: UQuestManagerComponent saved through SaveKit.
 *  The Quest System plugin doesn't know SaveKit; this subclass is the bridge.
 *
 *  Saves the whole quest state (quests, steps, objective progress, granted story tags,
 *  tracked quest) with the owner's SaveKit record, through SerializeQuestState.
 *
 *  While SaveKit is restoring the world at BeginPlay, the first quest evaluation
 *  (auto-start quests, passive objectives) waits for the restore to finish, so a loaded
 *  game doesn't briefly start its auto-start quests again before the save replaces them.
 *  If the save has no quest data, quests are evaluated as usual once the restore is done.
 *
 *  Story autosave: finishing a quest step with bAutoSave ticked (quest graph, step details)
 *  saves the game on the next frame - to the autosave slots, or to the session's slot.
 *  Nothing is saved while a save is being loaded; a save that can't start yet (another
 *  save in flight, a save blocker) is retried for a few seconds.
 */
UCLASS(ClassGroup=(Quest), meta=(BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorQuestManagerComponent : public UQuestManagerComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	/** Steps with bAutoSave save into SaveKit's autosave slots (AutoSave). Off = into the session's own slot (SaveGame) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest|Save")
	bool bStepSavesUseAutosaveSlots = true;

	// ISaveKitSaveable
	virtual void SerializeCustomData(FArchive& Ar, int32 DataVersion) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** SaveKit finished restoring. Runs the deferred first evaluation if the save didn't bring quest data */
	UFUNCTION()
	void HandleRestoreFinished(bool bFullWorld);

	/** Stops listening to SaveKit */
	void UnbindFromSaveKit();

	/** A step with bAutoSave was finished: save on the next frame, once the caller's code has finished too */
	UFUNCTION()
	void HandleSaveRequested(FGameplayTag QuestTag, FGameplayTag StepTag);

	/** Starts the save, or retries shortly if SaveKit can't save right now */
	void TrySave();

	/** Pending retry of a step save */
	FTimerHandle SaveRetryTimer;

	/** How many more times TrySave may retry the current request */
	int32 SaveRetriesLeft = 0;

	/** True while the first evaluation waits for SaveKit's restore */
	bool bWaitingForRestore = false;

	/** True once quest state was read from a save in this world */
	bool bLoadedFromSave = false;
};

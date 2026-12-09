// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorGameFlow.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHorrorGameOverSignature);

/**
 *  Game over for this world: controls locked, screen (and sound) fades to black, the HUD's "Game Over" event
 *  shows the message, then the newest save (autosaves included) is loaded - or the level restarts when there
 *  is no save. Once per world: the next world starts fresh.
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorGameFlowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** The game just ended (before the fade) */
	UPROPERTY(BlueprintAssignable, Category = "Game Flow")
	FHorrorGameOverSignature OnGameOver;

	/** ReloadDelay < 0 = stay on the game over screen (the HUD / a script decides what's next) */
	void GameOver(const FText& Message, float FadeTime, float ReloadDelay);

	bool IsGameOver() const { return bGameOver; }

	/** Loads the newest save, or restarts the level */
	void ReloadLastSave();

private:

	FTimerHandle ReloadTimer;
	bool bGameOver = false;
};

/** Blueprint / C++ entry points for the end of a run */
UCLASS()
class HORRORTEMPLATE_API UHorrorGameFlowLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  The player died: lock controls, fade to black over FadeTime, HUD "Game Over" with Message, and after
	 *  ReloadDelay seconds load the newest save (no save = restart the level). ReloadDelay < 0 = don't reload.
	 *  Only the first call per level counts
	 */
	UFUNCTION(BlueprintCallable, Category = "Game Flow", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "FadeTime,ReloadDelay"))
	static void GameOver(const UObject* WorldContextObject, FText Message, float FadeTime = 1.5f, float ReloadDelay = 4.0f);

	UFUNCTION(BlueprintPure, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static bool IsGameOver(const UObject* WorldContextObject);

	/** Loads the newest save (autosaves included), or restarts the level when there is none */
	UFUNCTION(BlueprintCallable, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static void ReloadLastSave(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static UHorrorGameFlowSubsystem* GetGameFlow(const UObject* WorldContextObject);
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorDifficulty.h"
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

/**
 *  Blueprint / C++ entry points for the end of a run and for the menus (New Game, Continue, Main Menu, Quit).
 *  Maps and the save slot come from Project Settings -> Game -> Horror Template (UHorrorProjectSettings).
 */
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

	/**
	 *  New Game: deletes every save (one playthrough), starts a SaveKit session in the Game Slot with the chosen
	 *  difficulty (kept in the save) and opens the New Game Map. Returns false when no New Game Map is set
	 */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static bool StartNewGame(const UObject* WorldContextObject, EHorrorDifficulty Difficulty = EHorrorDifficulty::Normal);

	/** The difficulty of the newest save (for a "Continue - Hard" label). False when there is no save */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static bool GetSavedGameDifficulty(const UObject* WorldContextObject, EHorrorDifficulty& Difficulty);

	/** Continue: loads the newest save (autosaves included). Returns false when there is none */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static bool ContinueGame(const UObject* WorldContextObject);

	/** There is a save to continue (e.g. enables the Continue button) */
	UFUNCTION(BlueprintPure, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static bool HasSavedGame(const UObject* WorldContextObject);

	/**
	 *  Back to the Main Menu Map: unpauses and ends the save session. Progress since the last autosave is lost.
	 *  Returns false when no Main Menu Map is set
	 */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static bool ReturnToMainMenu(const UObject* WorldContextObject);

	/** Closes the game (in the editor: stops Play) */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static void QuitGame(const UObject* WorldContextObject);
};

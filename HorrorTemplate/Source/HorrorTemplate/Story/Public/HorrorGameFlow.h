// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorDifficulty.h"
#include "HorrorGameFlow.generated.h"

class APlayerController;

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

	/** The chapter ended (before the fade) */
	UPROPERTY(BlueprintAssignable, Category = "Game Flow")
	FHorrorGameOverSignature OnChapterEnded;

	/**
	 *  End of a chapter: controls locked, fade to black over FadeTime, the HUD's Chapter End screen, then after
	 *  HoldTime the saves are deleted (bDeleteSave) and the main menu opens. HoldTime < 0 = stay (the HUD / a script
	 *  calls Return To Main Menu). Once per world; a game over can't interrupt it
	 */
	void EndChapter(const FText& ChapterTitle, const FText& ChapterSubtitle, float FadeTime, float HoldTime, bool bDeleteSave);

	bool IsChapterEnding() const { return bChapterEnding; }

	/** Loads the newest save, or restarts the level */
	void ReloadLastSave();

	/**
	 *  Fades the first player's screen and sound to black over Project Settings' Level Fade Out Time, then runs
	 *  Action (opens a map). Runs it at once without a fade time or a camera. False when a level change is
	 *  already on its way (Action is dropped). The world must not be paused (timers wait)
	 */
	bool RunAfterLevelFade(TFunction<void()>&& Action);

	/** A level change is fading out */
	bool IsLevelChangePending() const { return bLevelChangePending; }

	/** Cancels a pending level change that failed: fades back in */
	void AbortLevelChange();

private:

	void RunPendingLevelAction();

	/** After the end screen: deletes the saves (waits for a save in flight), then the main menu */
	void FinishChapter();

	FTimerHandle ReloadTimer;
	bool bGameOver = false;

	FTimerHandle ChapterTimer;
	bool bChapterEnding = false;
	bool bDeleteSaveAtChapterEnd = false;

	FTimerHandle LevelFadeTimer;
	TFunction<void()> PendingLevelAction;
	bool bLevelChangePending = false;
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

	/**
	 *  The chapter is over: lock controls, fade to black over FadeTime, HUD "Chapter End" with ChapterTitle /
	 *  ChapterSubtitle, and after HoldTime seconds delete the saves (bDeleteSave, so Continue doesn't drop the player
	 *  back before the ending) and open the main menu. HoldTime < 0 = stay on the end screen. Only the first call counts
	 */
	UFUNCTION(BlueprintCallable, Category = "Game Flow", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "FadeTime,HoldTime,bDeleteSave"))
	static void EndChapter(const UObject* WorldContextObject, FText ChapterTitle, FText ChapterSubtitle, float FadeTime = 2.0f, float HoldTime = 7.0f, bool bDeleteSave = true);

	UFUNCTION(BlueprintPure, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static bool IsChapterEnding(const UObject* WorldContextObject);

	/** Loads the newest save (autosaves included), or restarts the level when there is none */
	UFUNCTION(BlueprintCallable, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static void ReloadLastSave(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Game Flow", meta = (WorldContext = "WorldContextObject"))
	static UHorrorGameFlowSubsystem* GetGameFlow(const UObject* WorldContextObject);

	/**
	 *  New Game: deletes every save (one playthrough), starts a SaveKit session in the Game Slot with the chosen
	 *  difficulty (kept in the save) and opens the New Game Map after a short fade to black. Returns false when no
	 *  New Game Map is set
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

	/** Fades the player's screen and sound in from black (Project Settings' Level Fade In Time). Called when a level starts */
	static void FadeInLevel(APlayerController* PlayerController);

	/** Closes the game (in the editor: stops Play) */
	UFUNCTION(BlueprintCallable, Category = "Game Flow|Menu", meta = (WorldContext = "WorldContextObject"))
	static void QuitGame(const UObject* WorldContextObject);
};

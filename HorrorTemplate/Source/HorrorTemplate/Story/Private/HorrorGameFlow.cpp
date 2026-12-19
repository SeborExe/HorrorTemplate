// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorGameFlow.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"
#include "SaveKitSubsystem.h"
#include "SaveKitTypes.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"
#include "HorrorSettings.h"
#include "HorrorTemplate.h"
#include "MonologueComponent.h"
#include "SceneControlComponent.h"

void UHorrorGameFlowSubsystem::GameOver(const FText& Message, float FadeTime, float ReloadDelay)
{
	// the ending is already on screen: being caught in its fade doesn't count
	if (bGameOver || bChapterEnding)
	{
		return;
	}

	bGameOver = true;

	// the character has nothing more to say
	if (UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(this))
	{
		Monologue->StopMonologue();
	}

	if (USceneControlComponent* SceneControl = USceneControlComponent::GetSceneControl(this))
	{
		SceneControl->LockControls(true, true, true);
		SceneControl->FadeOut(FadeTime, FLinearColor::Black, true);
	}

	if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
		{
			HUD->ShowGameOver(Message);
		}
	}

	OnGameOver.Broadcast();

	if (ReloadDelay >= 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(ReloadTimer, FTimerDelegate::CreateUObject(this, &UHorrorGameFlowSubsystem::ReloadLastSave),
				FMath::Max(ReloadDelay, 0.01f), false);
		}
	}
}

void UHorrorGameFlowSubsystem::EndChapter(const FText& ChapterTitle, const FText& ChapterSubtitle, float FadeTime, float HoldTime, bool bDeleteSave)
{
	if (bChapterEnding || bGameOver)
	{
		return;
	}

	bChapterEnding = true;
	bDeleteSaveAtChapterEnd = bDeleteSave;

	if (UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(this))
	{
		Monologue->StopMonologue();
	}

	if (USceneControlComponent* SceneControl = USceneControlComponent::GetSceneControl(this))
	{
		SceneControl->LockControls(true, true, true);
		SceneControl->FadeOut(FadeTime, FLinearColor::Black, true);
	}

	if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
		{
			HUD->ShowChapterEnd(ChapterTitle, ChapterSubtitle);
		}
	}

	OnChapterEnded.Broadcast();

	if (HoldTime >= 0.0f)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(ChapterTimer, FTimerDelegate::CreateUObject(this, &UHorrorGameFlowSubsystem::FinishChapter),
				FMath::Max(FadeTime, 0.0f) + FMath::Max(HoldTime, 0.01f), false);
		}
	}
}

void UHorrorGameFlowSubsystem::FinishChapter()
{
	USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this);

	if (bDeleteSaveAtChapterEnd && SaveKit)
	{
		// an autosave from the last step may still be writing: delete after it, or it comes back
		if (SaveKit->IsSaving())
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(ChapterTimer, FTimerDelegate::CreateUObject(this, &UHorrorGameFlowSubsystem::FinishChapter), 0.25f, false);
				return;
			}
		}

		SaveKit->EndSession();
		for (const FSaveKitSlotInfo& Info : SaveKit->GetAllSlots(/*bIncludeAutosaves*/ true))
		{
			SaveKit->DeleteSlot(Info.SlotName, /*bAlsoDeleteAutosave*/ true);
		}
	}

	if (!UHorrorGameFlowLibrary::ReturnToMainMenu(this))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("End Chapter: no Main Menu Map set, staying on the end screen."));
	}
}

void UHorrorGameFlowSubsystem::ReloadLastSave()
{
	if (USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this))
	{
		FSaveKitSlotInfo Newest;
		if (SaveKit->GetNewestSlot(Newest, /*bIncludeAutosaves*/ true) && SaveKit->LoadGame(Newest.SlotName, ESaveKitLoadMode::OpenSavedMap))
		{
			return;
		}
	}

	UE_LOG(LogHorrorTemplate, Log, TEXT("Game over: no save to load, restarting the level."));
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

bool UHorrorGameFlowSubsystem::RunAfterLevelFade(TFunction<void()>&& Action)
{
	if (bLevelChangePending)
	{
		return false;
	}

	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	const float FadeTime = Project ? Project->LevelFadeOutTime : 0.0f;
	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	UWorld* World = GetWorld();

	if (FadeTime <= 0.0f || !CameraManager || !World)
	{
		Action();
		return true;
	}

	bLevelChangePending = true;
	PendingLevelAction = MoveTemp(Action);

	const float FromAlpha = CameraManager->bEnableFading ? CameraManager->FadeAmount : 0.0f;
	CameraManager->StartCameraFade(FromAlpha, 1.0f, FadeTime, FLinearColor::Black, /*bShouldFadeAudio*/ true, /*bHoldWhenFinished*/ true);

	World->GetTimerManager().SetTimer(LevelFadeTimer, FTimerDelegate::CreateUObject(this, &UHorrorGameFlowSubsystem::RunPendingLevelAction), FadeTime, false);
	return true;
}

void UHorrorGameFlowSubsystem::RunPendingLevelAction()
{
	TFunction<void()> Action = MoveTemp(PendingLevelAction);
	PendingLevelAction = nullptr;
	bLevelChangePending = false;

	if (Action)
	{
		Action();
	}
}

void UHorrorGameFlowSubsystem::AbortLevelChange()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LevelFadeTimer);
	}
	PendingLevelAction = nullptr;
	bLevelChangePending = false;

	if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0))
	{
		UHorrorGameFlowLibrary::FadeInLevel(PlayerController);
	}
}

void UHorrorGameFlowLibrary::FadeInLevel(APlayerController* PlayerController)
{
	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	if (!Project || Project->LevelFadeInTime <= 0.0f || !CameraManager)
	{
		return;
	}

	CameraManager->StartCameraFade(1.0f, 0.0f, Project->LevelFadeInTime, FLinearColor::Black, /*bShouldFadeAudio*/ true, /*bHoldWhenFinished*/ false);
}

void UHorrorGameFlowLibrary::GameOver(const UObject* WorldContextObject, FText Message, float FadeTime, float ReloadDelay)
{
	if (UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject))
	{
		GameFlow->GameOver(Message, FadeTime, ReloadDelay);
	}
}

bool UHorrorGameFlowLibrary::IsGameOver(const UObject* WorldContextObject)
{
	const UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject);
	return GameFlow && GameFlow->IsGameOver();
}

void UHorrorGameFlowLibrary::EndChapter(const UObject* WorldContextObject, FText ChapterTitle, FText ChapterSubtitle, float FadeTime, float HoldTime, bool bDeleteSave)
{
	if (UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject))
	{
		GameFlow->EndChapter(ChapterTitle, ChapterSubtitle, FadeTime, HoldTime, bDeleteSave);
	}
}

bool UHorrorGameFlowLibrary::IsChapterEnding(const UObject* WorldContextObject)
{
	const UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject);
	return GameFlow && GameFlow->IsChapterEnding();
}

void UHorrorGameFlowLibrary::ReloadLastSave(const UObject* WorldContextObject)
{
	if (UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject))
	{
		GameFlow->ReloadLastSave();
	}
}

UHorrorGameFlowSubsystem* UHorrorGameFlowLibrary::GetGameFlow(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UHorrorGameFlowSubsystem>() : nullptr;
}

// ---------------------------------------------------------------- menus

bool UHorrorGameFlowLibrary::StartNewGame(const UObject* WorldContextObject, EHorrorDifficulty Difficulty)
{
	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	if (!Project || Project->NewGameMap.IsNull())
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Start New Game: set the New Game Map in Project Settings -> Game -> Horror Template."));
		return false;
	}

	// everything happens once the screen is black
	TWeakObjectPtr<const UObject> WeakContext(WorldContextObject);
	auto Start = [WeakContext, Difficulty]()
	{
		const UObject* Context = WeakContext.Get();
		const UHorrorProjectSettings* Settings = UHorrorProjectSettings::Get();
		if (!Context || !Settings)
		{
			return;
		}

		if (USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(Context))
		{
			// one playthrough: the old one (and its autosaves) goes
			for (const FSaveKitSlotInfo& Info : SaveKit->GetAllSlots(/*bIncludeAutosaves*/ true))
			{
				SaveKit->DeleteSlot(Info.SlotName, /*bAlsoDeleteAutosave*/ true);
			}

			SaveKit->StartNewGame(Settings->GameSlot, Settings->GameSlot, /*bDeleteExistingSlot*/ true);
		}

		// after StartNewGame (it clears the session metadata the difficulty is written into)
		if (UHorrorDifficultySubsystem* DifficultySubsystem = UHorrorDifficultySubsystem::Get(Context))
		{
			DifficultySubsystem->SetDifficulty(Difficulty);
		}

		UGameplayStatics::OpenLevelBySoftObjectPtr(Context, Settings->NewGameMap);
	};

	if (UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject))
	{
		GameFlow->RunAfterLevelFade(MoveTemp(Start));
	}
	else
	{
		Start();
	}
	return true;
}

bool UHorrorGameFlowLibrary::ContinueGame(const UObject* WorldContextObject)
{
	USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(WorldContextObject);
	FSaveKitSlotInfo Newest;
	if (!SaveKit || !SaveKit->GetNewestSlot(Newest, /*bIncludeAutosaves*/ true))
	{
		return false;
	}

	UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject);
	if (!GameFlow)
	{
		return SaveKit->LoadGame(Newest.SlotName, ESaveKitLoadMode::OpenSavedMap);
	}

	// loads once the screen is black; a failed load fades back in
	TWeakObjectPtr<USaveKitSubsystem> WeakSaveKit(SaveKit);
	TWeakObjectPtr<UHorrorGameFlowSubsystem> WeakGameFlow(GameFlow);
	const FString SlotName = Newest.SlotName;
	GameFlow->RunAfterLevelFade([WeakSaveKit, WeakGameFlow, SlotName]()
	{
		USaveKitSubsystem* LoadingSaveKit = WeakSaveKit.Get();
		if (!LoadingSaveKit || !LoadingSaveKit->LoadGame(SlotName, ESaveKitLoadMode::OpenSavedMap))
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Continue: loading '%s' failed."), *SlotName);
			if (UHorrorGameFlowSubsystem* FlowSubsystem = WeakGameFlow.Get())
			{
				FlowSubsystem->AbortLevelChange();
			}
		}
	});
	return true;
}

bool UHorrorGameFlowLibrary::GetSavedGameDifficulty(const UObject* WorldContextObject, EHorrorDifficulty& Difficulty)
{
	Difficulty = EHorrorDifficulty::Normal;

	const USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(WorldContextObject);
	FSaveKitSlotInfo Newest;
	if (!SaveKit || !SaveKit->GetNewestSlot(Newest, /*bIncludeAutosaves*/ true))
	{
		return false;
	}

	// saves from before difficulty existed: Normal
	if (const FString* Text = Newest.Metadata.Find(UHorrorDifficultySubsystem::MetadataKey))
	{
		UHorrorDifficultySubsystem::ParseDifficulty(*Text, Difficulty);
	}
	return true;
}

bool UHorrorGameFlowLibrary::HasSavedGame(const UObject* WorldContextObject)
{
	const USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(WorldContextObject);
	return SaveKit && SaveKit->HasAnySave();
}

bool UHorrorGameFlowLibrary::ReturnToMainMenu(const UObject* WorldContextObject)
{
	const UHorrorProjectSettings* Project = UHorrorProjectSettings::Get();
	if (!Project || Project->MainMenuMap.IsNull())
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("Return To Main Menu: set the Main Menu Map in Project Settings -> Game -> Horror Template."));
		return false;
	}

	if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0))
	{
		PlayerController->SetPause(false);
	}

	TWeakObjectPtr<const UObject> WeakContext(WorldContextObject);
	auto Leave = [WeakContext]()
	{
		const UObject* Context = WeakContext.Get();
		const UHorrorProjectSettings* Settings = UHorrorProjectSettings::Get();
		if (!Context || !Settings)
		{
			return;
		}

		// the menu map is not part of the playthrough
		if (USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(Context))
		{
			SaveKit->EndSession();
		}

		UGameplayStatics::OpenLevelBySoftObjectPtr(Context, Settings->MainMenuMap);
	};

	// unpaused above, so the fade timer runs
	if (UHorrorGameFlowSubsystem* GameFlow = GetGameFlow(WorldContextObject))
	{
		GameFlow->RunAfterLevelFade(MoveTemp(Leave));
	}
	else
	{
		Leave();
	}
	return true;
}

void UHorrorGameFlowLibrary::QuitGame(const UObject* WorldContextObject)
{
	UKismetSystemLibrary::QuitGame(WorldContextObject, UGameplayStatics::GetPlayerController(WorldContextObject, 0), EQuitPreference::Quit, false);
}

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorldAndArgs GHorrorGameOverCommand(
	TEXT("Horror.GameOver"),
	TEXT("Horror.GameOver - ends the run as if the player was caught (fade, Game Over, reload the newest save)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UHorrorGameFlowLibrary::GameOver(World, NSLOCTEXT("HorrorGameFlow", "DebugGameOver", "Game Over"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GHorrorEndChapterCommand(
	TEXT("Horror.EndChapter"),
	TEXT("Horror.EndChapter [keep] - ends the chapter (fade, Chapter End screen, main menu). 'keep' = don't delete the saves."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bKeepSaves = Args.Num() > 0 && Args[0].Equals(TEXT("keep"), ESearchCase::IgnoreCase);
		UHorrorGameFlowLibrary::EndChapter(World, NSLOCTEXT("HorrorGameFlow", "DebugChapterTitle", "End of Chapter One"),
			NSLOCTEXT("HorrorGameFlow", "DebugChapterSubtitle", "Thanks for playing"), 2.0f, 5.0f, !bKeepSaves);
	}));

#endif

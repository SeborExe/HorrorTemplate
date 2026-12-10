// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorGameFlow.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "SaveKitSubsystem.h"
#include "SaveKitTypes.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"
#include "HorrorTemplate.h"
#include "MonologueComponent.h"
#include "SceneControlComponent.h"

void UHorrorGameFlowSubsystem::GameOver(const FText& Message, float FadeTime, float ReloadDelay)
{
	if (bGameOver)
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

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorldAndArgs GHorrorGameOverCommand(
	TEXT("Horror.GameOver"),
	TEXT("Horror.GameOver - ends the run as if the player was caught (fade, Game Over, reload the newest save)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UHorrorGameFlowLibrary::GameOver(World, NSLOCTEXT("HorrorGameFlow", "DebugGameOver", "Game Over"));
	}));

#endif

// Copyright Epic Games, Inc. All Rights Reserved.

#include "SceneAsyncActions.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "SceneControlComponent.h"

namespace SceneAsyncPrivate
{
	/** A timer with rate <= 0 doesn't run at all, so very short steps still wait a moment */
	static constexpr float MinStep = 0.01f;

	/** Pause between hiding the scene text and fading back in */
	static constexpr float PauseAfterText = 0.4f;

	template <typename UserClass>
	static bool StartStep(USceneControlComponent* SceneControl, FTimerHandle& Timer, UserClass* Object, void (UserClass::*Method)(), float Delay)
	{
		UWorld* World = SceneControl ? SceneControl->GetWorld() : nullptr;
		if (!World)
		{
			return false;
		}

		World->GetTimerManager().SetTimer(Timer, Object, Method, FMath::Max(Delay, MinStep), false);
		return true;
	}
}

// --- Fade Screen

UAsyncFadeScreen* UAsyncFadeScreen::FadeScreen(const UObject* WorldContextObject, bool bFadeOut, float Duration, FLinearColor Color)
{
	UAsyncFadeScreen* Action = NewObject<UAsyncFadeScreen>();
	Action->SceneControl = USceneControlComponent::GetSceneControl(WorldContextObject);
	Action->bShouldFadeOut = bFadeOut;
	Action->FadeDuration = Duration;
	Action->FadeColor = Color;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UAsyncFadeScreen::Activate()
{
	USceneControlComponent* Control = SceneControl.Get();
	if (!Control)
	{
		HandleFinished();
		return;
	}

	if (bShouldFadeOut)
	{
		Control->FadeOut(FadeDuration, FadeColor);
	}
	else
	{
		Control->FadeIn(FadeDuration);
	}

	if (!SceneAsyncPrivate::StartStep(Control, Timer, this, &ThisClass::HandleFinished, FadeDuration))
	{
		HandleFinished();
	}
}

void UAsyncFadeScreen::HandleFinished()
{
	Finished.Broadcast();
	SetReadyToDestroy();
}

// --- Time Skip

UAsyncTimeSkip* UAsyncTimeSkip::TimeSkip(const UObject* WorldContextObject, FText Text, float FadeTime, float TextTime, bool bLockControls)
{
	UAsyncTimeSkip* Action = NewObject<UAsyncTimeSkip>();
	Action->SceneControl = USceneControlComponent::GetSceneControl(WorldContextObject);
	Action->SkipText = Text;
	Action->FadeDuration = FadeTime;
	Action->TextDuration = TextTime;
	Action->bShouldLockControls = bLockControls;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UAsyncTimeSkip::Activate()
{
	USceneControlComponent* Control = SceneControl.Get();
	if (!Control)
	{
		Abort();
		return;
	}

	if (bShouldLockControls)
	{
		Control->LockControls(true, true, true);
	}

	Control->FadeOut(FadeDuration);

	if (!SceneAsyncPrivate::StartStep(Control, Timer, this, &ThisClass::HandleBlackout, FadeDuration))
	{
		Abort();
	}
}

void UAsyncTimeSkip::HandleBlackout()
{
	// the world may be changed here (teleport, lights, story flags)
	Blackout.Broadcast();

	USceneControlComponent* Control = SceneControl.Get();
	if (!Control)
	{
		Abort();
		return;
	}

	const bool bHasText = !SkipText.IsEmpty();
	if (bHasText)
	{
		Control->ShowSceneText(SkipText);
	}

	// without text, still stay black for a moment
	const float BlackTime = bHasText ? TextDuration : 0.5f;
	if (!SceneAsyncPrivate::StartStep(Control, Timer, this, &ThisClass::HandleTextDone, BlackTime))
	{
		Abort();
	}
}

void UAsyncTimeSkip::HandleTextDone()
{
	USceneControlComponent* Control = SceneControl.Get();
	if (!Control)
	{
		Abort();
		return;
	}

	if (!SkipText.IsEmpty())
	{
		Control->HideSceneText();
	}

	if (!SceneAsyncPrivate::StartStep(Control, Timer, this, &ThisClass::HandleFadeIn, SceneAsyncPrivate::PauseAfterText))
	{
		Abort();
	}
}

void UAsyncTimeSkip::HandleFadeIn()
{
	USceneControlComponent* Control = SceneControl.Get();
	if (!Control)
	{
		Abort();
		return;
	}

	Control->FadeIn(FadeDuration);

	if (!SceneAsyncPrivate::StartStep(Control, Timer, this, &ThisClass::HandleFinished, FadeDuration))
	{
		Abort();
	}
}

void UAsyncTimeSkip::HandleFinished()
{
	if (USceneControlComponent* Control = SceneControl.Get(); Control && bShouldLockControls)
	{
		Control->UnlockControls();
	}

	Finished.Broadcast();
	SetReadyToDestroy();
}

void UAsyncTimeSkip::Abort()
{
	if (USceneControlComponent* Control = SceneControl.Get())
	{
		Control->HideSceneText();
		Control->FadeIn(0.0f);
	}

	HandleFinished();
}

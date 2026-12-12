// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorThreatMusic.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "HorrorSettings.h"
#include "StalkerCharacter.h"

namespace HorrorThreatMusicPrivate
{
	constexpr float UpdateInterval = 0.2f;

	/** A catch cuts the music this fast */
	constexpr float CatchFadeOut = 0.3f;
}

UHorrorThreatMusicSubsystem* UHorrorThreatMusicSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UHorrorThreatMusicSubsystem>() : nullptr;
}

bool UHorrorThreatMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UHorrorThreatMusicSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	InWorld.GetTimerManager().SetTimer(UpdateTimer, FTimerDelegate::CreateUObject(this, &UHorrorThreatMusicSubsystem::Update),
		HorrorThreatMusicPrivate::UpdateInterval, true);
}

void UHorrorThreatMusicSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}

	if (TensionComponent)
	{
		TensionComponent->Stop();
	}
	if (ChaseComponent)
	{
		ChaseComponent->Stop();
	}

	Super::Deinitialize();
}

void UHorrorThreatMusicSubsystem::SetThreatMusicEnabled(bool bEnabled)
{
	bMusicEnabled = bEnabled;
	Update();
}

void UHorrorThreatMusicSubsystem::RegisterStalker(AStalkerCharacter* Stalker)
{
	if (Stalker)
	{
		Stalkers.AddUnique(Stalker);
	}
}

void UHorrorThreatMusicSubsystem::UnregisterStalker(AStalkerCharacter* Stalker)
{
	Stalkers.Remove(Stalker);
}

void UHorrorThreatMusicSubsystem::NotifyChaseStarted(AStalkerCharacter* Stalker)
{
	// a new chase while the chase music still plays (lingering, or a second stalker) has no sting
	if (bMusicEnabled && !bChasePlaying)
	{
		if (USoundBase* Sting = LoadSettingSound(UHorrorProjectSettings::Get()->ChaseSting))
		{
			UGameplayStatics::PlaySound2D(this, Sting, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bIsUISound*/ false);
		}
	}

	Update();
}

USoundBase* UHorrorThreatMusicSubsystem::LoadSettingSound(const TSoftObjectPtr<USoundBase>& Sound) const
{
	return Sound.IsNull() ? nullptr : Sound.LoadSynchronous();
}

void UHorrorThreatMusicSubsystem::Update()
{
	UWorld* World = GetWorld();
	const UHorrorProjectSettings* Settings = UHorrorProjectSettings::Get();
	if (!World || !Settings)
	{
		return;
	}

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Now = World->GetTimeSeconds();

	bool bAnyChasing = false;
	bool bAnyCatching = false;
	bool bAnyTense = false;
	USoundBase* ChaseOverride = nullptr;

	Stalkers.RemoveAll([](const TWeakObjectPtr<AStalkerCharacter>& Stalker) { return !Stalker.IsValid(); });

	for (const TWeakObjectPtr<AStalkerCharacter>& WeakStalker : Stalkers)
	{
		const AStalkerCharacter* Stalker = WeakStalker.Get();
		if (!Stalker || Stalker->IsHidden())
		{
			continue;
		}

		switch (Stalker->GetStalkerState())
		{
		case EStalkerState::Chase:
			bAnyChasing = true;
			if (!ChaseOverride && Stalker->ChaseMusic)
			{
				ChaseOverride = Stalker->ChaseMusic;
			}
			break;

		case EStalkerState::Catching:
			bAnyCatching = true;
			break;

		case EStalkerState::Investigate:
		case EStalkerState::Search:
		case EStalkerState::CheckHidingSpot:
			if (PlayerPawn && FVector::Dist(PlayerPawn->GetActorLocation(), Stalker->GetActorLocation()) <= Settings->TensionRange)
			{
				bAnyTense = true;
			}
			break;

		default:
			break;
		}
	}

	// off, or the jumpscare: everything goes quickly
	if (!bMusicEnabled || bAnyCatching)
	{
		const float FadeOut = bAnyCatching ? HorrorThreatMusicPrivate::CatchFadeOut : Settings->ChaseFadeOut;
		StopLoop(ChaseComponent, FadeOut, bChasePlaying);
		StopLoop(TensionComponent, bAnyCatching ? FadeOut : Settings->TensionFadeOut, bTensionPlaying);
		ChaseEndedTime = -1.0f;
		return;
	}

	// chase layer
	if (bAnyChasing)
	{
		ChaseEndedTime = -1.0f;
		USoundBase* Chase = ChaseOverride ? ChaseOverride : LoadSettingSound(Settings->ChaseMusic);
		StartLoop(ChaseComponent, Chase, Settings->ChaseFadeIn, bChasePlaying);
	}
	else if (bChasePlaying)
	{
		if (ChaseEndedTime < 0.0f)
		{
			ChaseEndedTime = Now;
		}
		else if (Now - ChaseEndedTime >= Settings->ChaseLingerTime)
		{
			StopLoop(ChaseComponent, Settings->ChaseFadeOut, bChasePlaying);
			ChaseEndedTime = -1.0f;
		}
	}

	// tension layer: not under the chase music
	if (bAnyTense && !bChasePlaying)
	{
		StartLoop(TensionComponent, LoadSettingSound(Settings->TensionMusic), Settings->TensionFadeIn, bTensionPlaying);
	}
	else
	{
		StopLoop(TensionComponent, bChasePlaying ? Settings->ChaseFadeIn : Settings->TensionFadeOut, bTensionPlaying);
	}
}

void UHorrorThreatMusicSubsystem::StartLoop(TObjectPtr<UAudioComponent>& Component, USoundBase* Sound, float FadeIn, bool& bPlaying)
{
	if (!Sound)
	{
		return;
	}

	if (!Component)
	{
		// kept between uses (no auto destroy), not carried to another level
		Component = UGameplayStatics::CreateSound2D(this, Sound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (!Component)
		{
			return;
		}

		// CreateSound2D makes a UI sound (plays on in the pause menu): the music pauses with the game
		Component->bIsUISound = false;
	}

	// another stalker's own chase music
	const bool bNewSound = Component->GetSound() != Sound;
	if (bNewSound)
	{
		Component->SetSound(Sound);
	}

	if (!bPlaying || bNewSound || !Component->IsPlaying())
	{
		Component->FadeIn(FadeIn);
		bPlaying = true;
	}
}

void UHorrorThreatMusicSubsystem::StopLoop(UAudioComponent* Component, float FadeOut, bool& bPlaying)
{
	if (!bPlaying)
	{
		return;
	}

	bPlaying = false;
	if (Component)
	{
		// fades to silence, then stops
		Component->FadeOut(FadeOut, 0.0f);
	}
}

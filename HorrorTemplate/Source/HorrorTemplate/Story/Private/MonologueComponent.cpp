// Copyright Epic Games, Inc. All Rights Reserved.

#include "MonologueComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"

namespace MonologuePrivate
{
	/** A timer with rate <= 0 doesn't run at all */
	constexpr float MinStep = 0.01f;

	/** Voices longer than this (or looping) are timed by their text instead */
	constexpr float MaxVoiceLength = 60.0f;
}

UMonologueComponent::UMonologueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UMonologueComponent* UMonologueComponent::GetMonologue(const UObject* WorldContextObject)
{
	const APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	return PlayerController ? PlayerController->FindComponentByClass<UMonologueComponent>() : nullptr;
}

// ---------------------------------------------------------------- requests

int32 UMonologueComponent::PlayMonologue(UMonologueData* Monologue, EMonologuePlayMode Mode)
{
	if (!Monologue)
	{
		return 0;
	}

	const FName OnceKey = Monologue->bOnlyOnce ? FName(*Monologue->GetPathName()) : NAME_None;
	return PlayLines(Monologue->Lines, Mode, OnceKey);
}

int32 UMonologueComponent::Say(const FText& Text, USoundBase* Voice, float Duration, EMonologuePlayMode Mode, bool bOnlyOnce)
{
	FMonologueLine Line;
	Line.Text = Text;
	Line.Voice = Voice;
	Line.Duration = Duration;

	return PlayLines({ Line }, Mode, bOnlyOnce ? MakeOnceKey(Line) : NAME_None);
}

int32 UMonologueComponent::PlayComment(const FMonologueComment& Comment, EMonologuePlayMode Mode)
{
	if (UMonologueData* Monologue = Comment.Monologue)
	{
		const bool bOnce = Comment.bOnlyOnce || Monologue->bOnlyOnce;
		return PlayLines(Monologue->Lines, Mode, bOnce ? FName(*Monologue->GetPathName()) : NAME_None);
	}

	if (Comment.Line.IsEmpty())
	{
		return 0;
	}

	return PlayLines({ Comment.Line }, Mode, Comment.bOnlyOnce ? MakeOnceKey(Comment.Line) : NAME_None);
}

int32 UMonologueComponent::PlayLines(const TArray<FMonologueLine>& Lines, EMonologuePlayMode Mode, FName OnceKey)
{
	TArray<FMonologueLine> Playable;
	for (const FMonologueLine& Line : Lines)
	{
		if (!Line.IsEmpty())
		{
			Playable.Add(Line);
		}
	}

	if (Playable.IsEmpty() || (!OnceKey.IsNone() && SaidOnce.Contains(OnceKey)))
	{
		return 0;
	}

	if (Mode == EMonologuePlayMode::IfSilent && IsSpeaking())
	{
		return 0;
	}

	// counted as said once it is accepted (a queued once-line can't be requested twice meanwhile)
	if (!OnceKey.IsNone())
	{
		SaidOnce.AddUnique(OnceKey);
	}

	FQueuedMonologue Entry;
	Entry.Lines = MoveTemp(Playable);
	Entry.Id = NextId++;
	const int32 Id = Entry.Id;

	if (Mode == EMonologuePlayMode::Interrupt)
	{
		Queue.Insert(MoveTemp(Entry), 0);
		if (CurrentId != 0)
		{
			FinishCurrent(true);
			return Id;
		}
	}
	else
	{
		Queue.Add(MoveTemp(Entry));
	}

	StartNext();
	return Id;
}

void UMonologueComponent::StopMonologue()
{
	TArray<FQueuedMonologue> Dropped = MoveTemp(Queue);
	Queue.Reset();

	if (CurrentId != 0)
	{
		const int32 StoppedId = CurrentId;
		ClearLine();
		CurrentId = 0;
		CurrentLines.Reset();
		OnMonologueFinished.Broadcast(StoppedId, true);
	}

	// waiting ones end too, so nothing waits forever on them
	for (const FQueuedMonologue& Entry : Dropped)
	{
		OnMonologueFinished.Broadcast(Entry.Id, true);
	}
}

bool UMonologueComponent::IsPlaying(int32 MonologueId) const
{
	if (MonologueId == 0)
	{
		return false;
	}

	if (CurrentId == MonologueId)
	{
		return true;
	}

	return Queue.ContainsByPredicate([MonologueId](const FQueuedMonologue& Entry) { return Entry.Id == MonologueId; });
}

bool UMonologueComponent::WasSaid(UMonologueData* Monologue) const
{
	return Monologue && SaidOnce.Contains(FName(*Monologue->GetPathName()));
}

void UMonologueComponent::SetSubtitlesEnabled(bool bEnabled)
{
	bShowSubtitles = bEnabled;

	if (!bEnabled)
	{
		if (UHorrorHUDWidget* HUD = GetHUD())
		{
			HUD->HideSubtitle();
		}
	}
}

FName UMonologueComponent::MakeOnceKey(const FMonologueLine& Line)
{
	// the same sentence (or the same recording) is the same once-line wherever it is set
	const FString Source = Line.Voice ? Line.Voice->GetPathName() : Line.Text.ToString();
	return FName(*FString::Printf(TEXT("Line_%08X"), GetTypeHash(Source)));
}

// ---------------------------------------------------------------- playback

void UMonologueComponent::StartNext()
{
	if (CurrentId != 0 || Queue.IsEmpty())
	{
		return;
	}

	FQueuedMonologue Entry = MoveTemp(Queue[0]);
	Queue.RemoveAt(0);

	CurrentId = Entry.Id;
	CurrentLines = MoveTemp(Entry.Lines);
	CurrentLine = 0;
	StartLine();
}

void UMonologueComponent::StartLine()
{
	UWorld* World = GetWorld();
	if (!World || !CurrentLines.IsValidIndex(CurrentLine))
	{
		FinishCurrent(false);
		return;
	}

	const FMonologueLine& Line = CurrentLines[CurrentLine];
	const float LineTime = GetLineTime(Line);

	if (Line.Voice)
	{
		// a UI-independent 2D voice that pauses with the game
		VoiceComponent = UGameplayStatics::SpawnSound2D(this, Line.Voice, VoiceVolume);
	}

	if (bShowSubtitles && !Line.Text.IsEmpty())
	{
		if (UHorrorHUDWidget* HUD = GetHUD())
		{
			HUD->ShowSubtitle(Line.Speaker, Line.Text, LineTime);
		}
	}

	OnLineStarted.Broadcast(Line.Speaker, Line.Text);

	World->GetTimerManager().SetTimer(LineTimer, this, &UMonologueComponent::EndLine, FMath::Max(LineTime, MonologuePrivate::MinStep), false);
}

void UMonologueComponent::EndLine()
{
	UWorld* World = GetWorld();
	const float Pause = CurrentLines.IsValidIndex(CurrentLine) ? CurrentLines[CurrentLine].PauseAfter : 0.0f;

	ClearLine();
	++CurrentLine;

	if (!World)
	{
		FinishCurrent(false);
		return;
	}

	// the next line (or the end) after this line's pause
	if (CurrentLines.IsValidIndex(CurrentLine))
	{
		World->GetTimerManager().SetTimer(LineTimer, this, &UMonologueComponent::StartLine, FMath::Max(Pause, MonologuePrivate::MinStep), false);
	}
	else
	{
		World->GetTimerManager().SetTimer(LineTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FinishCurrent(false);
		}), FMath::Max(Pause, MonologuePrivate::MinStep), false);
	}
}

void UMonologueComponent::FinishCurrent(bool bInterrupted)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LineTimer);
	}

	ClearLine();

	const int32 FinishedId = CurrentId;
	CurrentId = 0;
	CurrentLines.Reset();
	CurrentLine = 0;

	if (FinishedId != 0)
	{
		OnMonologueFinished.Broadcast(FinishedId, bInterrupted);
	}

	StartNext();
}

void UMonologueComponent::ClearLine()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LineTimer);
	}

	if (UAudioComponent* Voice = VoiceComponent.Get())
	{
		Voice->Stop();
	}
	VoiceComponent.Reset();

	if (UHorrorHUDWidget* HUD = GetHUD())
	{
		HUD->HideSubtitle();
	}
}

float UMonologueComponent::GetLineTime(const FMonologueLine& Line) const
{
	if (Line.Duration > 0.0f)
	{
		return Line.Duration;
	}

	if (Line.Voice && !Line.Voice->IsLooping())
	{
		const float VoiceLength = Line.Voice->GetDuration();
		if (VoiceLength > 0.0f && VoiceLength < MonologuePrivate::MaxVoiceLength)
		{
			return VoiceLength + VoiceTail;
		}
	}

	// reading time
	const float Characters = static_cast<float>(Line.Text.ToString().Len());
	return FMath::Clamp(Characters / FMath::Max(ReadingSpeed, 1.0f) + 0.6f, MinLineTime, FMath::Max(MaxLineTime, MinLineTime));
}

UHorrorHUDWidget* UMonologueComponent::GetHUD() const
{
	const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(GetOwner());
	return HorrorController ? HorrorController->GetHUDWidget() : nullptr;
}

void UMonologueComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LineTimer);
	}

	if (UAudioComponent* Voice = VoiceComponent.Get())
	{
		Voice->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- library

UMonologueComponent* UHorrorMonologueLibrary::GetMonologueComponent(const UObject* WorldContextObject)
{
	return UMonologueComponent::GetMonologue(WorldContextObject);
}

int32 UHorrorMonologueLibrary::Say(const UObject* WorldContextObject, FText Text, USoundBase* Voice, float Duration, EMonologuePlayMode Mode, bool bOnlyOnce)
{
	UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(WorldContextObject);
	return Monologue ? Monologue->Say(Text, Voice, Duration, Mode, bOnlyOnce) : 0;
}

int32 UHorrorMonologueLibrary::PlayMonologue(const UObject* WorldContextObject, UMonologueData* MonologueData, EMonologuePlayMode Mode)
{
	UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(WorldContextObject);
	return Monologue ? Monologue->PlayMonologue(MonologueData, Mode) : 0;
}

int32 UHorrorMonologueLibrary::PlayComment(const UObject* WorldContextObject, const FMonologueComment& Comment, EMonologuePlayMode Mode)
{
	UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(WorldContextObject);
	return Monologue ? Monologue->PlayComment(Comment, Mode) : 0;
}

void UHorrorMonologueLibrary::StopMonologue(const UObject* WorldContextObject)
{
	if (UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(WorldContextObject))
	{
		Monologue->StopMonologue();
	}
}

bool UHorrorMonologueLibrary::IsSpeaking(const UObject* WorldContextObject)
{
	const UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(WorldContextObject);
	return Monologue && Monologue->IsSpeaking();
}

// ---------------------------------------------------------------- async

UAsyncPlayMonologue* UAsyncPlayMonologue::PlayMonologueAndWait(const UObject* WorldContextObject, UMonologueData* Monologue, EMonologuePlayMode Mode)
{
	UAsyncPlayMonologue* Action = NewObject<UAsyncPlayMonologue>();
	Action->Component = UMonologueComponent::GetMonologue(WorldContextObject);
	Action->MonologueAsset = Monologue;
	Action->PlayMode = Mode;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

UAsyncPlayMonologue* UAsyncPlayMonologue::SayAndWait(const UObject* WorldContextObject, FText Text, USoundBase* Voice, float Duration, EMonologuePlayMode Mode)
{
	UAsyncPlayMonologue* Action = NewObject<UAsyncPlayMonologue>();
	Action->Component = UMonologueComponent::GetMonologue(WorldContextObject);
	Action->bIsSay = true;
	Action->SayText = Text;
	Action->SayVoice = Voice;
	Action->SayDuration = Duration;
	Action->PlayMode = Mode;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UAsyncPlayMonologue::Activate()
{
	UMonologueComponent* Monologue = Component.Get();
	if (!Monologue)
	{
		Finish();
		return;
	}

	Monologue->OnMonologueFinished.AddDynamic(this, &UAsyncPlayMonologue::HandleFinished);

	PlayingId = bIsSay
		? Monologue->Say(SayText, SayVoice, SayDuration, PlayMode, false)
		: Monologue->PlayMonologue(MonologueAsset, PlayMode);

	// skipped (said once already, IfSilent while talking, empty) or already over: go on at once
	if (PlayingId == 0 || !Monologue->IsPlaying(PlayingId))
	{
		Finish();
	}
}

void UAsyncPlayMonologue::HandleFinished(int32 MonologueId, bool bInterrupted)
{
	if (MonologueId == PlayingId)
	{
		Finish();
	}
}

void UAsyncPlayMonologue::Finish()
{
	if (UMonologueComponent* Monologue = Component.Get())
	{
		Monologue->OnMonologueFinished.RemoveDynamic(this, &UAsyncPlayMonologue::HandleFinished);
	}

	PlayingId = 0;
	Finished.Broadcast();
	SetReadyToDestroy();
}

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MonologueTypes.h"
#include "SaveKitSaveable.h"
#include "MonologueComponent.generated.h"

class UAudioComponent;
class UHorrorHUDWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMonologueLineSignature, const FText&, Speaker, const FText&, Text);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMonologueFinishedSignature, int32, MonologueId, bool, bInterrupted);

/**
 *  The player character's voice: monologues and comments shown as subtitles (HUD "Subtitle" /
 *  "Hide Subtitle") with optional recorded lines, while the game goes on - no input is taken.
 *  Lives on the player controller (AHorrorMainPlayerController::Monologue).
 *
 *  Requests are queued (EMonologuePlayMode: Queue / Interrupt / IfSilent); each gets an id (0 = not played)
 *  and OnMonologueFinished(Id, bInterrupted) when it ends. Line time: Duration, else the voice's length,
 *  else the reading time of the text (ReadingSpeed characters per second, MinLineTime..MaxLineTime).
 *
 *  "Only once" monologues / comments are remembered (saved with the controller, SaveKit), keyed by the asset
 *  or by the line's text - so the character never says the same once-line twice in a playthrough.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UMonologueComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UMonologueComponent();

	/** The local player's monologue component (on their controller) */
	static UMonologueComponent* GetMonologue(const UObject* WorldContextObject);

	/** Plays a monologue asset. Returns its id, 0 when skipped (IfSilent while talking, already said once, empty) */
	UFUNCTION(BlueprintCallable, Category = "Monologue")
	int32 PlayMonologue(UMonologueData* Monologue, EMonologuePlayMode Mode = EMonologuePlayMode::Queue);

	/** Says one line. bOnlyOnce: keyed by the text, said once per playthrough */
	UFUNCTION(BlueprintCallable, Category = "Monologue")
	int32 Say(const FText& Text, USoundBase* Voice = nullptr, float Duration = 0.0f, EMonologuePlayMode Mode = EMonologuePlayMode::Queue, bool bOnlyOnce = false);

	/** Plays a comment slot (asset or single line) */
	int32 PlayComment(const FMonologueComment& Comment, EMonologuePlayMode Mode);

	/** Plays lines; OnceKey not none = only once (saved) */
	int32 PlayLines(const TArray<FMonologueLine>& Lines, EMonologuePlayMode Mode, FName OnceKey);

	/** Stops the current line and clears the queue */
	UFUNCTION(BlueprintCallable, Category = "Monologue")
	void StopMonologue();

	UFUNCTION(BlueprintPure, Category = "Monologue")
	bool IsSpeaking() const { return CurrentId != 0 || Queue.Num() > 0; }

	/** The monologue with this id is playing or waiting */
	bool IsPlaying(int32 MonologueId) const;

	/** A once-monologue / once-line was already said */
	UFUNCTION(BlueprintPure, Category = "Monologue")
	bool WasSaid(UMonologueData* Monologue) const;

	/** Subtitles on screen (a settings option). Voices play either way */
	UFUNCTION(BlueprintCallable, Category = "Monologue")
	void SetSubtitlesEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Monologue")
	bool AreSubtitlesEnabled() const { return bShowSubtitles; }

	/** A line started (the HUD gets it too) */
	UPROPERTY(BlueprintAssignable, Category = "Monologue")
	FMonologueLineSignature OnLineStarted;

	/** A monologue ended (bInterrupted: stopped or cut off) */
	UPROPERTY(BlueprintAssignable, Category = "Monologue")
	FMonologueFinishedSignature OnMonologueFinished;

	/** Reading speed for lines without a voice / duration (characters per second) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 1))
	float ReadingSpeed = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0.1, Units = "s"))
	float MinLineTime = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0.1, Units = "s"))
	float MaxLineTime = 8.0f;

	/** Extra time a subtitle stays after its voice ends */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0, Units = "s"))
	float VoiceTail = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0))
	float VoiceVolume = 1.0f;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Once-lines / once-monologues already said. Saved */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Monologue")
	TArray<FName> SaidOnce;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	bool bShowSubtitles = true;

private:

	struct FQueuedMonologue
	{
		TArray<FMonologueLine> Lines;
		int32 Id = 0;
	};

	/** Starts the next queued monologue, if nothing is playing */
	void StartNext();

	void StartLine();
	void EndLine();
	void FinishCurrent(bool bInterrupted);

	/** Stops the voice and hides the subtitle */
	void ClearLine();

	float GetLineTime(const FMonologueLine& Line) const;

	UHorrorHUDWidget* GetHUD() const;

	static FName MakeOnceKey(const FMonologueLine& Line);

	TArray<FQueuedMonologue> Queue;
	TArray<FMonologueLine> CurrentLines;
	int32 CurrentId = 0;
	int32 CurrentLine = 0;
	int32 NextId = 1;

	TWeakObjectPtr<UAudioComponent> VoiceComponent;
	FTimerHandle LineTimer;
};

/** Blueprint nodes for the player character's monologue */
UCLASS()
class HORRORTEMPLATE_API UHorrorMonologueLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** The player character says one line (subtitle + optional voice). Returns the id (0 = skipped) */
	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Duration,Mode,bOnlyOnce"))
	static int32 Say(const UObject* WorldContextObject, FText Text, USoundBase* Voice = nullptr, float Duration = 0.0f,
		EMonologuePlayMode Mode = EMonologuePlayMode::Queue, bool bOnlyOnce = false);

	/** Plays a monologue asset. Returns the id (0 = skipped) */
	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Mode"))
	static int32 PlayMonologue(const UObject* WorldContextObject, UMonologueData* Monologue, EMonologuePlayMode Mode = EMonologuePlayMode::Queue);

	/** Plays a comment slot (asset or single line, once or not) */
	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Mode"))
	static int32 PlayComment(const UObject* WorldContextObject, const FMonologueComment& Comment, EMonologuePlayMode Mode = EMonologuePlayMode::IfSilent);

	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (WorldContext = "WorldContextObject"))
	static void StopMonologue(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Monologue", meta = (WorldContext = "WorldContextObject"))
	static bool IsSpeaking(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Monologue", meta = (WorldContext = "WorldContextObject"))
	static UMonologueComponent* GetMonologueComponent(const UObject* WorldContextObject);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMonologueAsyncSignature);

/**
 *  "Play Monologue And Wait" / "Say And Wait": plays, then Finished when it ends (also when it was skipped
 *  or cut off, so a script never hangs). Use it to chain a scene: walk in -> say -> wait -> door slams.
 */
UCLASS()
class HORRORTEMPLATE_API UAsyncPlayMonologue : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", AdvancedDisplay = "Mode"))
	static UAsyncPlayMonologue* PlayMonologueAndWait(const UObject* WorldContextObject, UMonologueData* Monologue, EMonologuePlayMode Mode = EMonologuePlayMode::Queue);

	UFUNCTION(BlueprintCallable, Category = "Monologue", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", AdvancedDisplay = "Duration,Mode"))
	static UAsyncPlayMonologue* SayAndWait(const UObject* WorldContextObject, FText Text, USoundBase* Voice = nullptr, float Duration = 0.0f, EMonologuePlayMode Mode = EMonologuePlayMode::Queue);

	/** It ended (or was skipped / cut off) */
	UPROPERTY(BlueprintAssignable)
	FMonologueAsyncSignature Finished;

	virtual void Activate() override;

private:

	UFUNCTION()
	void HandleFinished(int32 MonologueId, bool bInterrupted);

	void Finish();

	TWeakObjectPtr<UMonologueComponent> Component;

	UPROPERTY()
	TObjectPtr<UMonologueData> MonologueAsset;

	FText SayText;

	UPROPERTY()
	TObjectPtr<USoundBase> SayVoice;

	float SayDuration = 0.0f;
	EMonologuePlayMode PlayMode = EMonologuePlayMode::Queue;
	int32 PlayingId = 0;
	bool bIsSay = false;
};

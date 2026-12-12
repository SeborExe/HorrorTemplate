// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorThreatMusic.generated.h"

class AStalkerCharacter;
class UAudioComponent;
class USoundBase;

/**
 *  Music driven by the stalkers (one for the whole level, however many stalkers there are):
 *   - Tension: a low loop while a stalker close to the player (TensionRange) checks a noise, searches or looks
 *     into a hiding spot. Fades in / out slowly.
 *   - Chase: while any stalker chases. Keeps playing ChaseLingerTime after the last one lost the player, then
 *     fades out. A chase stops the tension. A catch cuts both quickly (the jumpscare plays alone).
 *   - Chase sting: a one-shot when a chase starts, not again while the chase music still plays.
 *  Sounds and times: Project Settings -> Game -> Horror Template -> Threat Music; a stalker's Chase Music
 *  overrides the chase loop. The loops must be looping assets with the Music sound class (Music volume).
 *  Scripts: Set Threat Music Enabled (off for a cutscene; fades out).
 *  Stalkers register themselves (BeginPlay / EndPlay); the state is checked 5 times a second.
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorThreatMusicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UHorrorThreatMusicSubsystem* Get(const UObject* WorldContextObject);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Off: both loops fade out and stay off (a cutscene, a calm scene). On again: they follow the stalkers */
	UFUNCTION(BlueprintCallable, Category = "Threat Music")
	void SetThreatMusicEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Threat Music")
	bool IsThreatMusicEnabled() const { return bMusicEnabled; }

	UFUNCTION(BlueprintPure, Category = "Threat Music")
	bool IsChaseMusicPlaying() const { return bChasePlaying; }

	UFUNCTION(BlueprintPure, Category = "Threat Music")
	bool IsTensionMusicPlaying() const { return bTensionPlaying; }

	// called by AStalkerCharacter
	void RegisterStalker(AStalkerCharacter* Stalker);
	void UnregisterStalker(AStalkerCharacter* Stalker);
	void NotifyChaseStarted(AStalkerCharacter* Stalker);

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	void Update();

	/** Starts (or re-targets) a 2D loop; creates the audio component on first use */
	void StartLoop(TObjectPtr<UAudioComponent>& Component, USoundBase* Sound, float FadeIn, bool& bPlaying);
	void StopLoop(UAudioComponent* Component, float FadeOut, bool& bPlaying);

	USoundBase* LoadSettingSound(const TSoftObjectPtr<USoundBase>& Sound) const;

	TArray<TWeakObjectPtr<AStalkerCharacter>> Stalkers;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TensionComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChaseComponent;

	FTimerHandle UpdateTimer;

	bool bMusicEnabled = true;
	bool bTensionPlaying = false;
	bool bChasePlaying = false;

	/** Game time the last chaser stopped chasing (linger), or < 0 while someone chases */
	float ChaseEndedTime = -1.0f;
};

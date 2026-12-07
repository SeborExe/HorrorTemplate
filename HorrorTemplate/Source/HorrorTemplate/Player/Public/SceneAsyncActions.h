// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Engine/TimerHandle.h"
#include "SceneAsyncActions.generated.h"

class USceneControlComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSceneAsyncSignature);

/**
 *  Blueprint node "Fade Screen": fades the screen out (and keeps it black) or back in,
 *  then fires Finished. Uses the player's USceneControlComponent.
 */
UCLASS()
class HORRORTEMPLATE_API UAsyncFadeScreen : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:

	/** Fades out (bFadeOut) or in over Duration, then fires Finished */
	UFUNCTION(BlueprintCallable, Category = "Scene", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", AdvancedDisplay = "Color"))
	static UAsyncFadeScreen* FadeScreen(const UObject* WorldContextObject, bool bFadeOut = true, float Duration = 1.0f, FLinearColor Color = FLinearColor::Black);

	/** The fade is complete */
	UPROPERTY(BlueprintAssignable)
	FSceneAsyncSignature Finished;

	virtual void Activate() override;

private:

	void HandleFinished();

	TWeakObjectPtr<USceneControlComponent> SceneControl;
	FTimerHandle Timer;
	FLinearColor FadeColor = FLinearColor::Black;
	float FadeDuration = 1.0f;
	bool bShouldFadeOut = true;
};

/**
 *  Blueprint node "Time Skip" ("you go to sleep... 3:00 AM"):
 *  lock controls -> fade to black -> Blackout (change the world here: move the player, switch
 *  lights, set story flags) -> scene text for TextTime -> fade back in -> unlock -> Finished.
 */
UCLASS()
class HORRORTEMPLATE_API UAsyncTimeSkip : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:

	/**
	 *  Text: shown on black, e.g. "3:00 AM" (empty = none). FadeTime: each fade, seconds.
	 *  TextTime: how long the text stays. bLockControls: lock movement / look / interaction meanwhile
	 */
	UFUNCTION(BlueprintCallable, Category = "Scene", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject"))
	static UAsyncTimeSkip* TimeSkip(const UObject* WorldContextObject, FText Text, float FadeTime = 1.5f, float TextTime = 3.0f, bool bLockControls = true);

	/** The screen is fully black: change the world now */
	UPROPERTY(BlueprintAssignable)
	FSceneAsyncSignature Blackout;

	/** Faded back in, controls unlocked */
	UPROPERTY(BlueprintAssignable)
	FSceneAsyncSignature Finished;

	virtual void Activate() override;

private:

	void HandleBlackout();
	void HandleTextDone();
	void HandleFadeIn();
	void HandleFinished();

	/** Fails safe: unlocks and ends the node */
	void Abort();

	TWeakObjectPtr<USceneControlComponent> SceneControl;
	FTimerHandle Timer;
	FText SkipText;
	float FadeDuration = 1.5f;
	float TextDuration = 3.0f;
	bool bShouldLockControls = true;
};

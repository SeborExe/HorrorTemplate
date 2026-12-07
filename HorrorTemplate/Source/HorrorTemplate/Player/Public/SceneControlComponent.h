// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SceneControlComponent.generated.h"

class APlayerController;
class UInteractionComponent;

/**
 *  Scripted-scene controls for the player: lock / unlock input, fade the screen, show a line of
 *  scene text ("3:00 AM", chapter titles - the layout is the HUD's "Show Scene Text" event).
 *
 *  Lives on AHorrorMainPlayerController ("Scene Control"); Get Scene Control finds it from anywhere.
 *  The timed versions are async Blueprint nodes: Fade Screen and Time Skip (SceneAsyncActions.h).
 *
 *  Locks use the engine's stacked SetIgnoreMoveInput / SetIgnoreLookInput, so they combine with
 *  the forced look; this component takes each lock once and Unlock Controls releases exactly
 *  what it took. Interaction is blocked on the possessed pawn's UInteractionComponent
 *  (an inspected item is put back first).
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API USceneControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	USceneControlComponent();

	/** The player's scene control (adds one to a controller that has none) */
	UFUNCTION(BlueprintPure, Category = "Scene", meta = (WorldContext = "WorldContextObject"))
	static USceneControlComponent* GetSceneControl(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	/** Locks the chosen controls. Calling again changes what is locked; it doesn't stack */
	UFUNCTION(BlueprintCallable, Category = "Scene")
	void LockControls(bool bLockMovement = true, bool bLockLook = true, bool bLockInteraction = true);

	/** Releases everything Lock Controls took */
	UFUNCTION(BlueprintCallable, Category = "Scene")
	void UnlockControls();

	UFUNCTION(BlueprintPure, Category = "Scene")
	bool AreControlsLocked() const { return bMoveLocked || bLookLocked || LockedInteraction.IsValid(); }

	/** Fades the screen (and optionally the sound) to Color over Duration and stays there until Fade In */
	UFUNCTION(BlueprintCallable, Category = "Scene", meta = (AdvancedDisplay = "Color,bFadeAudio"))
	void FadeOut(float Duration = 1.0f, FLinearColor Color = FLinearColor::Black, bool bFadeAudio = true);

	/** Fades back from the current fade over Duration */
	UFUNCTION(BlueprintCallable, Category = "Scene")
	void FadeIn(float Duration = 1.0f);

	/** True after Fade Out until Fade In is called */
	UFUNCTION(BlueprintPure, Category = "Scene")
	bool IsFadedOut() const { return bFadedOut; }

	/** Shows a line of scene text through the HUD ("Show Scene Text" event in WBP_HUD) */
	UFUNCTION(BlueprintCallable, Category = "Scene")
	void ShowSceneText(const FText& Text);

	/** Hides the scene text ("Hide Scene Text" event in WBP_HUD) */
	UFUNCTION(BlueprintCallable, Category = "Scene")
	void HideSceneText();

protected:

	/** Releases the locks if the controller goes away mid-scene */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	APlayerController* GetPlayerController() const;

	/** Interaction component of the possessed pawn, or null */
	UInteractionComponent* GetPawnInteraction() const;

	/** The interaction component this component blocked (released on unlock even after a pawn change) */
	TWeakObjectPtr<UInteractionComponent> LockedInteraction;

	FLinearColor FadeColor = FLinearColor::Black;
	bool bFadingAudio = true;
	bool bFadedOut = false;
	bool bMoveLocked = false;
	bool bLookLocked = false;
};

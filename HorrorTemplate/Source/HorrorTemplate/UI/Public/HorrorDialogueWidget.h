// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/UI/DialogueMainWidget.h"
#include "HorrorUIFade.h"
#include "HorrorDialogueWidget.generated.h"

class UAudioComponent;
class USoundBase;
class UTextBlock;

/**
 *  The game's dialogue view (parent of WBP_Dialogue; started by UHorrorConversationComponent).
 *  Per line:
 *   - the speaker's name (node's Speaker Name, else the Dialogue component's Speaker Name);
 *   - the text typed out letter by letter (CharactersPerSecond). A voiced line (node's Voice) plays its
 *     sound at the speaker and types along with it; an unvoiced one plays the speaker's Babble Sound every
 *     few letters;
 *   - finished: a Continue line waits for a click / Space / Enter / E / pad A (voiced lines go on by
 *     themselves after the voice, bAutoAdvanceVoicedLines); a Choice line shows its answers.
 *  Answers: mouse (the BP's buttons call Select Visible Option / Highlight Visible Option), number keys 1-9,
 *  arrows / W S / pad up-down + confirm. A Choice Time Limit counts down (Choice Timer Updated); at zero the
 *  node's timeout answer is picked, without one the talk ends.
 *  Esc / pad Start opens the pause menu (the game pauses: typing, voice and the timer wait).
 *
 *  The Blueprint lays it out: optional text blocks named SpeakerText and LineText are filled here; everything
 *  else goes through the events below. Make the answer buttons not focusable (keys go to this widget).
 *  Fades (UI Fades in Project Settings): the view fades in when a talk starts; an optional widget named ContinueHint
 *  (the "continue" marker) blinks while it is shown.
 */
UCLASS(Abstract)
class HORRORTEMPLATE_API UHorrorDialogueWidget : public UDialogueMainWidget
{
	GENERATED_BODY()

public:

	UHorrorDialogueWidget(const FObjectInitializer& ObjectInitializer);

	/** Letters per second of an unvoiced line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text", meta = (ClampMin = 1))
	float CharactersPerSecond = 40.0f;

	/** A voiced line is fully typed at this share of its voice's length */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text", meta = (ClampMin = 0.1, ClampMax = 1))
	float VoicedTypingShare = 0.85f;

	/** Babble sound every this many letters (unvoiced lines; the speaker's Babble Sound) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text", meta = (ClampMin = 1))
	int32 BabbleEveryLetters = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text", meta = (ClampMin = 0))
	float BabbleVolume = 0.6f;

	/** Voiced Continue lines go on by themselves after the voice (a click still skips) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text")
	bool bAutoAdvanceVoicedLines = true;

	/** Pause after the voice before the next line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Text", meta = (ClampMin = 0, Units = "s"))
	float AutoAdvanceDelay = 0.6f;

	/** Finish the text (typing) or go on: a click on the dialogue, Space / Enter / E */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void AdvanceOrSkip();

	/** Picks the answer shown at VisibleIndex (0 = top) - from the answer buttons */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void SelectVisibleOption(int32 VisibleIndex);

	/** Marks the answer at VisibleIndex as the current one (mouse hover) */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void HighlightVisibleOption(int32 VisibleIndex);

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool IsTyping() const { return bTyping; }

	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool AreOptionsShown() const { return bOptionsShown; }

protected:

	/** A new line starts: name, full text (typed out after this), voiced or not */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Line Started"))
	void BP_OnLineStarted(const FText& SpeakerName, const FText& FullText, bool bVoiced);

	/** The typed part of the text changed (also filled into LineText when there is one) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Line Text Updated"))
	void BP_OnLineTextUpdated(const FText& VisibleText);

	/** The whole line is shown. bWaitsForContinue: a Continue / End line now waits for the player ("click" hint) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Line Finished"))
	void BP_OnLineFinished(bool bWaitsForContinue);

	/** Show the answers, top to bottom in this order (visible index = array index). TimeLimit 0 = no timer */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Show Options"))
	void BP_OnShowOptions(const TArray<FDialogueOptionView>& Options, float TimeLimit);

	/** An answer was picked (or the line changed): hide the answers */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Hide Options"))
	void BP_OnHideOptions();

	/** The current answer for the keys / pad (highlight it) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Option Highlighted"))
	void BP_OnOptionHighlighted(int32 VisibleIndex);

	/** The answer timer: Alpha 1 -> 0, seconds left */
	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue", meta = (DisplayName = "Choice Timer Updated"))
	void BP_OnChoiceTimerUpdated(float Alpha, float SecondsLeft);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpeakerText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LineText;

	/** The "continue" marker (e.g. a small triangle): blinks while shown */
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ContinueHint;

	virtual void NativeOnActivated() override;

	virtual void NativeShowNode(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDeactivated() override;

private:

	void SetVisibleText(int32 NumChars);
	void FinishTyping();
	void ShowOptions();
	void HideOptions();
	void MoveHighlight(int32 Direction);
	void PlayVoice(USoundBase* Voice);
	void StopVoice();
	void PlayBabble();
	void OpenPauseMenu();
	bool IsVisibleOptionSelectable(int32 VisibleIndex) const;

	FDialogueNode CurrentNode;
	TArray<FDialogueOptionView> CurrentOptions;
	FString TypedText;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoiceComponent;

	float TypeElapsed = 0.0f;
	float TypeSpeed = 40.0f;
	int32 VisibleChars = 0;
	int32 LettersSinceBabble = 0;
	int32 HighlightedIndex = INDEX_NONE;
	float ChoiceTimeLeft = 0.0f;
	float AutoAdvanceTimer = 0.0f;
	bool bTyping = false;
	bool bOptionsShown = false;
	bool bVoicedLine = false;
	bool bHasNode = false;

	/** The view's fade-in */
	FHorrorUIFader ViewFader;

	/** Seconds the continue hint has been shown (its blink phase); below 0 = hidden */
	float ContinueHintShownTime = -1.0f;

	void UpdateContinueHintBlink(float DeltaTime);
};

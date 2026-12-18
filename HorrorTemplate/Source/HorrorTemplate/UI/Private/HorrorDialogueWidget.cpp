// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorDialogueWidget.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Dialogue/DialogueComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HorrorMainPlayerController.h"
#include "HorrorSettings.h"

UHorrorDialogueWidget::UHorrorDialogueWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// keys come here (the answer buttons should not take the focus)
	SetIsFocusable(true);
}

// ---------------------------------------------------------------- lines

void UHorrorDialogueWidget::NativeShowNode(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options)
{
	Super::NativeShowNode(Node, Options);

	StopVoice();
	HideOptions();

	CurrentNode = Node;
	CurrentOptions = Options;
	TypedText = Node.Text.ToString();
	bHasNode = true;
	TypeElapsed = 0.0f;
	VisibleChars = 0;
	LettersSinceBabble = BabbleEveryLetters - 1; // the first letter babbles
	AutoAdvanceTimer = 0.0f;
	HighlightedIndex = INDEX_NONE;

	const UDialogueComponent* DialogueComponent = GetDialogueComponent();
	const FText Speaker = DialogueComponent ? DialogueComponent->GetSpeakerNameFor(Node) : Node.SpeakerName;
	if (SpeakerText)
	{
		SpeakerText->SetText(Speaker);
	}

	// a voiced line types along with its voice
	bVoicedLine = Node.Voice != nullptr;
	TypeSpeed = CharactersPerSecond;
	if (bVoicedLine)
	{
		PlayVoice(Node.Voice);
		const float Duration = Node.Voice->GetDuration();
		if (Duration > 0.0f && !Node.Voice->IsLooping() && TypedText.Len() > 0)
		{
			TypeSpeed = TypedText.Len() / FMath::Max(Duration * VoicedTypingShare, 0.2f);
		}
	}

	BP_OnLineStarted(Speaker, Node.Text, bVoicedLine);

	bTyping = true;
	SetVisibleText(0);
	if (TypedText.IsEmpty())
	{
		FinishTyping();
	}
}

void UHorrorDialogueWidget::SetVisibleText(int32 NumChars)
{
	VisibleChars = FMath::Clamp(NumChars, 0, TypedText.Len());
	const FText Visible = FText::FromString(TypedText.Left(VisibleChars));

	if (LineText)
	{
		LineText->SetText(Visible);
	}
	BP_OnLineTextUpdated(Visible);
}

void UHorrorDialogueWidget::FinishTyping()
{
	if (!bHasNode)
	{
		return;
	}

	bTyping = false;
	SetVisibleText(TypedText.Len());

	if (CurrentNode.Flow == EDialogueFlow::Choice && CurrentOptions.Num() > 0)
	{
		BP_OnLineFinished(false);
		ShowOptions();
	}
	else
	{
		BP_OnLineFinished(true);
	}
}

void UHorrorDialogueWidget::AdvanceOrSkip()
{
	if (!bHasNode)
	{
		return;
	}

	if (bTyping)
	{
		// the whole text now; the voice keeps talking
		FinishTyping();
		return;
	}

	if (bOptionsShown)
	{
		SelectVisibleOption(HighlightedIndex);
		return;
	}

	StopVoice();
	RequestContinue();
}

// ---------------------------------------------------------------- answers

bool UHorrorDialogueWidget::IsVisibleOptionSelectable(int32 VisibleIndex) const
{
	return CurrentOptions.IsValidIndex(VisibleIndex) && !CurrentOptions[VisibleIndex].bLocked;
}

void UHorrorDialogueWidget::ShowOptions()
{
	bOptionsShown = true;
	ChoiceTimeLeft = CurrentNode.ChoiceTimeLimit;

	HighlightedIndex = INDEX_NONE;
	for (int32 Index = 0; Index < CurrentOptions.Num(); ++Index)
	{
		if (IsVisibleOptionSelectable(Index))
		{
			HighlightedIndex = Index;
			break;
		}
	}

	BP_OnShowOptions(CurrentOptions, CurrentNode.ChoiceTimeLimit);
	BP_OnOptionHighlighted(HighlightedIndex);
}

void UHorrorDialogueWidget::HideOptions()
{
	if (!bOptionsShown)
	{
		return;
	}

	bOptionsShown = false;
	BP_OnHideOptions();
}

void UHorrorDialogueWidget::SelectVisibleOption(int32 VisibleIndex)
{
	if (!bOptionsShown)
	{
		// still typing: the first press shows the answers
		if (bTyping)
		{
			FinishTyping();
		}
		return;
	}

	if (!IsVisibleOptionSelectable(VisibleIndex))
	{
		return;
	}

	const int32 OptionIndex = CurrentOptions[VisibleIndex].OptionIndex;
	StopVoice();
	HideOptions();
	RequestSelectOption(OptionIndex);
}

void UHorrorDialogueWidget::HighlightVisibleOption(int32 VisibleIndex)
{
	if (!bOptionsShown || !IsVisibleOptionSelectable(VisibleIndex) || VisibleIndex == HighlightedIndex)
	{
		return;
	}

	HighlightedIndex = VisibleIndex;
	BP_OnOptionHighlighted(HighlightedIndex);
}

void UHorrorDialogueWidget::MoveHighlight(int32 Direction)
{
	if (!bOptionsShown || CurrentOptions.Num() == 0)
	{
		return;
	}

	// next selectable one that way, wrapping around
	const int32 Count = CurrentOptions.Num();
	int32 Index = HighlightedIndex == INDEX_NONE ? (Direction > 0 ? -1 : Count) : HighlightedIndex;
	for (int32 Step = 0; Step < Count; ++Step)
	{
		Index = (Index + Direction + Count) % Count;
		if (IsVisibleOptionSelectable(Index))
		{
			HighlightVisibleOption(Index);
			return;
		}
	}
}

// ---------------------------------------------------------------- tick

void UHorrorDialogueWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	UpdateContinueHintBlink(InDeltaTime);

	// the pause menu: everything waits (the voice is paused by the engine)
	if (!bHasNode || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}

	if (bTyping)
	{
		TypeElapsed += InDeltaTime;
		const int32 Target = FMath::Min(FMath::FloorToInt(TypeElapsed * TypeSpeed), TypedText.Len());

		// babble on new letters (unvoiced lines)
		for (int32 CharIndex = VisibleChars; CharIndex < Target; ++CharIndex)
		{
			if (!bVoicedLine && FChar::IsAlnum(TypedText[CharIndex]) && ++LettersSinceBabble >= BabbleEveryLetters)
			{
				LettersSinceBabble = 0;
				PlayBabble();
			}
		}

		if (Target != VisibleChars)
		{
			SetVisibleText(Target);
		}
		if (Target >= TypedText.Len())
		{
			FinishTyping();
		}
		return;
	}

	// the answer timer
	if (bOptionsShown && CurrentNode.ChoiceTimeLimit > 0.0f)
	{
		ChoiceTimeLeft = FMath::Max(ChoiceTimeLeft - InDeltaTime, 0.0f);
		BP_OnChoiceTimerUpdated(ChoiceTimeLeft / CurrentNode.ChoiceTimeLimit, ChoiceTimeLeft);

		if (ChoiceTimeLeft <= 0.0f)
		{
			// the timeout answer if it is shown and open, else silence ends the talk
			const int32 VisibleTimeout = CurrentOptions.IndexOfByPredicate(
				[this](const FDialogueOptionView& View) { return View.OptionIndex == CurrentNode.TimeoutOption; });

			if (IsVisibleOptionSelectable(VisibleTimeout))
			{
				SelectVisibleOption(VisibleTimeout);
			}
			else if (UDialogueComponent* DialogueComponent = GetDialogueComponent())
			{
				HideOptions();
				DialogueComponent->EndDialogue();
			}
		}
		return;
	}

	// a voiced line goes on by itself once the voice is done
	if (bVoicedLine && bAutoAdvanceVoicedLines && !bOptionsShown && CurrentNode.Flow != EDialogueFlow::Choice)
	{
		if (!IsValid(VoiceComponent) || !VoiceComponent->IsPlaying())
		{
			AutoAdvanceTimer += InDeltaTime;
			if (AutoAdvanceTimer >= AutoAdvanceDelay)
			{
				AutoAdvanceTimer = 0.0f;
				RequestContinue();
			}
		}
	}
}

// ---------------------------------------------------------------- input

FReply UHorrorDialogueWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
	{
		OpenPauseMenu();
		return FReply::Handled();
	}

	if (Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		// a key still held from starting the talk (E on the speaker) must not skip the first line
		if (!InKeyEvent.IsRepeat())
		{
			AdvanceOrSkip();
		}
		return FReply::Handled();
	}

	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
	{
		MoveHighlight(-1);
		return FReply::Handled();
	}

	if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
	{
		MoveHighlight(1);
		return FReply::Handled();
	}

	// 1-9 on the top row and the numpad
	static const FKey NumberKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	static const FKey NumPadKeys[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
		EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
	for (int32 Number = 0; Number < 9; ++Number)
	{
		if (Key == NumberKeys[Number] || Key == NumPadKeys[Number])
		{
			SelectVisibleOption(Number);
			return FReply::Handled();
		}
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UHorrorDialogueWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// a click anywhere goes on; the answers are clicked on their own buttons
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && !bOptionsShown)
	{
		AdvanceOrSkip();
		return FReply::Handled();
	}

	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UHorrorDialogueWidget::OpenPauseMenu()
{
	if (AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwningPlayer()))
	{
		PlayerController->OpenPauseMenu();
	}
}

void UHorrorDialogueWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float FadeTime = ProjectSettings ? ProjectSettings->DialogueFadeInTime : 0.25f;
	if (HorrorUIFade::AreEnabled() && FadeTime > KINDA_SMALL_NUMBER)
	{
		SetRenderOpacity(0.0f);
		ViewFader.FadeTo(this, 1.0f, FadeTime);
	}
	else
	{
		ViewFader.StopAll(false);
		SetRenderOpacity(1.0f);
	}
}

void UHorrorDialogueWidget::UpdateContinueHintBlink(float DeltaTime)
{
	if (!ContinueHint)
	{
		return;
	}

	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float BlinkTime = ProjectSettings ? ProjectSettings->ContinueHintBlinkTime : 1.0f;
	const float MinOpacity = ProjectSettings ? FMath::Clamp(ProjectSettings->ContinueHintMinOpacity, 0.0f, 1.0f) : 0.25f;

	if (!HorrorUIFade::IsShown(ContinueHint->GetVisibility()) || !HorrorUIFade::AreEnabled() || BlinkTime <= KINDA_SMALL_NUMBER)
	{
		if (ContinueHintShownTime >= 0.0f)
		{
			ContinueHintShownTime = -1.0f;
			ContinueHint->SetRenderOpacity(1.0f);
		}
		return;
	}

	// starts bright when it appears, then pulses (real time: keeps blinking in the pause menu's background)
	ContinueHintShownTime = FMath::Max(ContinueHintShownTime, 0.0f) + DeltaTime;
	const float Wave = 0.5f + 0.5f * FMath::Cos(ContinueHintShownTime * UE_TWO_PI / BlinkTime);
	ContinueHint->SetRenderOpacity(FMath::Lerp(MinOpacity, 1.0f, Wave));
}

void UHorrorDialogueWidget::NativeOnDeactivated()
{
	StopVoice();
	bHasNode = false;
	bTyping = false;
	HideOptions();

	ViewFader.StopAll(true);
	if (ContinueHint)
	{
		ContinueHintShownTime = -1.0f;
		ContinueHint->SetRenderOpacity(1.0f);
	}

	Super::NativeOnDeactivated();
}

// ---------------------------------------------------------------- sound

void UHorrorDialogueWidget::PlayVoice(USoundBase* Voice)
{
	StopVoice();
	if (!Voice)
	{
		return;
	}

	// from the speaker's head when it stands in the world (and is faced), else plain 2D (a phone)
	const UDialogueComponent* DialogueComponent = GetDialogueComponent();
	AActor* SpeakerActor = DialogueComponent ? DialogueComponent->GetOwner() : nullptr;
	if (SpeakerActor && DialogueComponent->bFaceSpeaker)
	{
		USceneComponent* AttachTo = SpeakerActor->GetRootComponent();
		FName Socket = NAME_None;
		if (USkeletalMeshComponent* Body = SpeakerActor->FindComponentByClass<USkeletalMeshComponent>();
			Body && !DialogueComponent->LookAtSocket.IsNone() && Body->DoesSocketExist(DialogueComponent->LookAtSocket))
		{
			AttachTo = Body;
			Socket = DialogueComponent->LookAtSocket;
		}

		if (AttachTo)
		{
			VoiceComponent = UGameplayStatics::SpawnSoundAttached(Voice, AttachTo, Socket, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, true, 1.0f, 1.0f, 0.0f, nullptr, nullptr, true);
			return;
		}
	}

	VoiceComponent = UGameplayStatics::CreateSound2D(this, Voice, 1.0f, 1.0f, 0.0f, nullptr, false, true);
	if (VoiceComponent)
	{
		// paused with the game like everything else
		VoiceComponent->bIsUISound = false;
		VoiceComponent->Play();
	}
}

void UHorrorDialogueWidget::StopVoice()
{
	if (IsValid(VoiceComponent))
	{
		VoiceComponent->Stop();
	}
	VoiceComponent = nullptr;
}

void UHorrorDialogueWidget::PlayBabble()
{
	const UDialogueComponent* DialogueComponent = GetDialogueComponent();
	USoundBase* Babble = DialogueComponent ? DialogueComponent->BabbleSound.Get() : nullptr;
	if (!Babble)
	{
		return;
	}

	const FVector2D Range = DialogueComponent->BabblePitchRange;
	const float Pitch = FMath::FRandRange(static_cast<float>(FMath::Min(Range.X, Range.Y)), static_cast<float>(FMath::Max(Range.X, Range.Y)));
	UGameplayStatics::PlaySound2D(this, Babble, BabbleVolume, Pitch, 0.0f, nullptr, nullptr, /*bIsUISound*/ false);
}

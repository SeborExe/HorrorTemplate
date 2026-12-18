// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorMenus.h"
#include "Camera/CameraActor.h"
#include "CoreGlobals.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "HorrorSettings.h"
#include "HorrorGameFlow.h"
#include "HorrorTemplate.h"
#include "HorrorUIFade.h"

// ---------------------------------------------------------------- menu widget

UHorrorMenuWidget::UHorrorMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UHorrorMenuWidget::NativeConstruct()
{
	// before the Construct graph: it may hide child screens, which must not fade out on the first frame
	ConstructedFrame = GFrameCounter;

	Super::NativeConstruct();

	PlayFadeIn();
}

void UHorrorMenuWidget::NativeDestruct()
{
	// gone from the screen: end in the state that was asked for
	ScreenFader.StopAll(false);
	if (bHiding)
	{
		bHiding = false;
		Super::SetVisibility(PendingVisibility);
	}
	if (bClosing)
	{
		bClosing = false;
		Super::SetVisibility(VisibilityBeforeClose);
	}
	SetRenderOpacity(1.0f);

	Super::NativeDestruct();
}

bool UHorrorMenuWidget::CanFade() const
{
	return bFadeScreen && HorrorUIFade::AreEnabled() && !IsDesignTime() && IsConstructed() && GetScreenFadeTime() > KINDA_SMALL_NUMBER;
}

float UHorrorMenuWidget::GetScreenFadeTime() const
{
	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	return ProjectSettings ? ProjectSettings->MenuFadeTime : 0.2f;
}

void UHorrorMenuWidget::SetVisibility(ESlateVisibility InVisibility)
{
	// while the screen (or its parent) is being built nothing is on screen yet: no fade
	if (!CanFade() || GFrameCounter == ConstructedFrame)
	{
		if (bHiding)
		{
			bHiding = false;
			ScreenFader.Cancel(this);
			SetRenderOpacity(1.0f);
		}
		Super::SetVisibility(InVisibility);
		return;
	}

	if (HorrorUIFade::IsShown(InVisibility))
	{
		const bool bWasHidden = bHiding || !HorrorUIFade::IsShown(GetVisibility());
		const bool bWasFading = bHiding;
		bHiding = false;
		Super::SetVisibility(InVisibility);

		if (bWasHidden)
		{
			// from where a fade-out left it
			if (!bWasFading)
			{
				SetRenderOpacity(0.0f);
			}
			ScreenFader.FadeTo(this, 1.0f, GetScreenFadeTime());
		}
		return;
	}

	if (bHiding)
	{
		PendingVisibility = InVisibility;
		return;
	}

	if (!HorrorUIFade::IsShown(GetVisibility()))
	{
		Super::SetVisibility(InVisibility);
		return;
	}

	// stays drawn without input while it fades, then the hidden visibility
	bHiding = true;
	PendingVisibility = InVisibility;
	Super::SetVisibility(ESlateVisibility::HitTestInvisible);

	TWeakObjectPtr<UHorrorMenuWidget> WeakMenu(this);
	ScreenFader.FadeTo(this, 0.0f, GetScreenFadeTime(), TOptional<ESlateVisibility>(), [WeakMenu]()
	{
		if (UHorrorMenuWidget* Menu = WeakMenu.Get())
		{
			Menu->FinishHide();
		}
	});
}

void UHorrorMenuWidget::FinishHide()
{
	if (!bHiding)
	{
		return;
	}

	bHiding = false;
	Super::SetVisibility(PendingVisibility);
	SetRenderOpacity(1.0f);
}

void UHorrorMenuWidget::PlayFadeIn()
{
	if (!CanFade() || !HorrorUIFade::IsShown(GetVisibility()) || bHiding)
	{
		if (!bHiding)
		{
			SetRenderOpacity(1.0f);
		}
		return;
	}

	SetRenderOpacity(0.0f);
	ScreenFader.FadeTo(this, 1.0f, GetScreenFadeTime());
}

void UHorrorMenuWidget::FadeOutAndRemove()
{
	if (bClosing)
	{
		return;
	}

	if (!CanFade() || !IsInViewport())
	{
		RemoveFromParent();
		return;
	}

	// a hide in progress: the screen goes away anyway
	if (bHiding)
	{
		bHiding = false;
		Super::SetVisibility(PendingVisibility);
		RemoveFromParent();
		return;
	}

	bClosing = true;
	VisibilityBeforeClose = GetVisibility();
	Super::SetVisibility(ESlateVisibility::HitTestInvisible);

	TWeakObjectPtr<UHorrorMenuWidget> WeakMenu(this);
	ScreenFader.FadeTo(this, 0.0f, GetScreenFadeTime(), TOptional<ESlateVisibility>(), [WeakMenu]()
	{
		if (UHorrorMenuWidget* Menu = WeakMenu.Get())
		{
			Menu->FinishClose();
		}
	});
}

void UHorrorMenuWidget::FinishClose()
{
	if (!bClosing)
	{
		return;
	}

	bClosing = false;
	RemoveFromParent();
	Super::SetVisibility(VisibilityBeforeClose);
	SetRenderOpacity(1.0f);
}

void UHorrorMenuWidget::CancelClose()
{
	if (!bClosing)
	{
		return;
	}

	bClosing = false;
	Super::SetVisibility(VisibilityBeforeClose);
	ScreenFader.FadeTo(this, 1.0f, GetScreenFadeTime());
}

FReply UHorrorMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		PlayMenuSound(this, EHorrorMenuSound::Back);
		Back();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UHorrorMenuWidget::PlayMenuSound(const UObject* WorldContextObject, EHorrorMenuSound MenuSound)
{
	switch (MenuSound)
	{
	case EHorrorMenuSound::Hover:
		HorrorDefaultSounds::PlayUI(WorldContextObject, &UHorrorProjectSettings::MenuHoverSound);
		break;
	case EHorrorMenuSound::Click:
		HorrorDefaultSounds::PlayUI(WorldContextObject, &UHorrorProjectSettings::MenuClickSound);
		break;
	case EHorrorMenuSound::Back:
		HorrorDefaultSounds::PlayUI(WorldContextObject, &UHorrorProjectSettings::MenuBackSound);
		break;
	}
}

// ---------------------------------------------------------------- menu controller

AHorrorMenuPlayerController::AHorrorMenuPlayerController()
{
	bShowMouseCursor = true;
}

void AHorrorMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	// volumes, gamma, VHS strength
	if (UHorrorSettingsSubsystem* SettingsSubsystem = UHorrorSettingsSubsystem::Get(this))
	{
		SettingsSubsystem->ApplyToPlayer(this);
	}

	// the menu scene's camera: tagged, else the first one
	ACameraActor* MenuCamera = nullptr;
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(MenuCameraTag))
		{
			MenuCamera = *It;
			break;
		}

		if (!MenuCamera)
		{
			MenuCamera = *It;
		}
	}

	if (MenuCamera)
	{
		SetViewTargetWithBlend(MenuCamera, 0.0f);
	}

	UHorrorGameFlowLibrary::FadeInLevel(this);

	if (MenuWidgetClass)
	{
		MenuWidget = CreateWidget<UHorrorMenuWidget>(this, MenuWidgetClass);
	}

	if (MenuWidget)
	{
		MenuWidget->AddToPlayerScreen(10);

		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(MenuWidget->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("'%s' has no Menu Widget Class."), *GetNameSafe(this));
	}

	bShowMouseCursor = true;
}

// ---------------------------------------------------------------- menu game mode

AHorrorMenuGameMode::AHorrorMenuGameMode()
{
	PlayerControllerClass = AHorrorMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

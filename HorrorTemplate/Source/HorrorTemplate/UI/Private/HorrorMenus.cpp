// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorMenus.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "HorrorSettings.h"
#include "HorrorGameFlow.h"
#include "HorrorTemplate.h"

// ---------------------------------------------------------------- menu widget

UHorrorMenuWidget::UHorrorMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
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

// Copyright Epic Games, Inc. All Rights Reserved.

#include "SceneControlComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"
#include "InteractionComponent.h"

USceneControlComponent::USceneControlComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

USceneControlComponent* USceneControlComponent::GetSceneControl(const UObject* WorldContextObject, int32 PlayerIndex)
{
	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex);
	if (!PlayerController)
	{
		return nullptr;
	}

	USceneControlComponent* SceneControl = PlayerController->FindComponentByClass<USceneControlComponent>();

	// AHorrorMainPlayerController has one; any other controller gets one on first use
	if (!SceneControl)
	{
		SceneControl = NewObject<USceneControlComponent>(PlayerController, TEXT("SceneControl"));
		SceneControl->RegisterComponent();
	}

	return SceneControl;
}

void USceneControlComponent::LockControls(bool bLockMovement, bool bLockLook, bool bLockInteraction)
{
	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	// engine locks are counters: change each only when its state changes
	if (bLockMovement != bMoveLocked)
	{
		PlayerController->SetIgnoreMoveInput(bLockMovement);
		bMoveLocked = bLockMovement;
	}

	if (bLockLook != bLookLocked)
	{
		PlayerController->SetIgnoreLookInput(bLockLook);
		bLookLocked = bLockLook;
	}

	const bool bInteractionLocked = LockedInteraction.IsValid();
	if (bLockInteraction && !bInteractionLocked)
	{
		if (UInteractionComponent* Interaction = GetPawnInteraction())
		{
			if (Interaction->IsInspecting())
			{
				Interaction->CancelInspect();
			}

			Interaction->SetInteractionBlocked(true);
			LockedInteraction = Interaction;
		}
	}
	else if (!bLockInteraction && bInteractionLocked)
	{
		LockedInteraction->SetInteractionBlocked(false);
		LockedInteraction.Reset();
	}
}

void USceneControlComponent::UnlockControls()
{
	LockControls(false, false, false);
}

void USceneControlComponent::FadeOut(float Duration, FLinearColor Color, bool bFadeAudio)
{
	const APlayerController* PlayerController = GetPlayerController();
	APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	if (!CameraManager)
	{
		return;
	}

	FadeColor = Color;
	bFadingAudio = bFadeAudio;
	bFadedOut = true;

	// from wherever the fade is now, and hold at full until Fade In
	const float FromAlpha = CameraManager->bEnableFading ? CameraManager->FadeAmount : 0.0f;
	CameraManager->StartCameraFade(FromAlpha, 1.0f, FMath::Max(Duration, 0.0f), FadeColor, bFadingAudio, true);
}

void USceneControlComponent::FadeIn(float Duration)
{
	const APlayerController* PlayerController = GetPlayerController();
	APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	if (!CameraManager)
	{
		return;
	}

	bFadedOut = false;

	const float FromAlpha = CameraManager->bEnableFading ? CameraManager->FadeAmount : 0.0f;
	CameraManager->StartCameraFade(FromAlpha, 0.0f, FMath::Max(Duration, 0.0f), FadeColor, bFadingAudio, false);
}

void USceneControlComponent::ShowSceneText(const FText& Text)
{
	if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(GetPlayerController()))
	{
		if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
		{
			HUD->ShowSceneText(Text);
		}
	}
}

void USceneControlComponent::HideSceneText()
{
	if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(GetPlayerController()))
	{
		if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
		{
			HUD->HideSceneText();
		}
	}
}

void USceneControlComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnlockControls();

	Super::EndPlay(EndPlayReason);
}

APlayerController* USceneControlComponent::GetPlayerController() const
{
	return Cast<APlayerController>(GetOwner());
}

UInteractionComponent* USceneControlComponent::GetPawnInteraction() const
{
	const APlayerController* PlayerController = GetPlayerController();
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UInteractionComponent>() : nullptr;
}

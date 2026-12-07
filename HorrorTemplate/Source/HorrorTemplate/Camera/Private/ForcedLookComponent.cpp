// Copyright Epic Games, Inc. All Rights Reserved.

#include "ForcedLookComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InteractionComponent.h"

UForcedLookComponent::UForcedLookComponent()
{
	// ticks only while a look runs
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UForcedLookComponent::LookAtLocation(FVector Location, float TurnTime, float HoldTime, bool bLockMovement)
{
	TargetComponent.Reset();
	TargetSocket = NAME_None;
	TargetLocation = Location;

	BeginLook(TurnTime, HoldTime, bLockMovement);
}

void UForcedLookComponent::LookAtComponent(USceneComponent* Target, FName SocketName, float TurnTime, float HoldTime, bool bLockMovement)
{
	if (!Target)
	{
		return;
	}

	TargetComponent = Target;
	TargetSocket = SocketName;
	TargetLocation = GetTargetLocation();

	BeginLook(TurnTime, HoldTime, bLockMovement);
}

void UForcedLookComponent::StopForcedLook()
{
	if (bActive)
	{
		FinishLook(true);
	}
}

void UForcedLookComponent::BeginLook(float TurnTime, float HoldTime, bool bLockMovement)
{
	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	CancelInspection(PlayerController);

	// stacked engine locks: take each one once, however many looks replace each other
	if (!bLookLocked)
	{
		PlayerController->SetIgnoreLookInput(true);
		bLookLocked = true;
	}

	if (bLockMovement != bMoveLocked)
	{
		PlayerController->SetIgnoreMoveInput(bLockMovement);
		bMoveLocked = bLockMovement;
	}

	StartRotation = PlayerController->GetControlRotation().Quaternion();
	TurnDuration = FMath::Max(TurnTime, 0.0f);
	HoldDuration = HoldTime;
	Elapsed = 0.0f;
	bActive = true;

	// no turn time = snap now, so the first frame already shows the target
	if (TurnDuration <= 0.0f)
	{
		PlayerController->SetControlRotation(GetDesiredRotation(PlayerController));
	}

	SetComponentTickEnabled(true);
}

void UForcedLookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* PlayerController = GetPlayerController();
	if (!bActive || !PlayerController)
	{
		FinishLook(bActive);
		return;
	}

	Elapsed += DeltaTime;

	// a moving target is followed; a destroyed one leaves the view on its last position
	if (TargetComponent.IsValid())
	{
		TargetLocation = GetTargetLocation();
	}

	const FRotator Desired = GetDesiredRotation(PlayerController);
	FRotator NewRotation;

	if (Elapsed < TurnDuration)
	{
		const float Alpha = FMath::InterpEaseInOut(0.0f, 1.0f, Elapsed / TurnDuration, TurnEaseExponent);
		NewRotation = FQuat::Slerp(StartRotation, Desired.Quaternion(), Alpha).Rotator();
	}
	else
	{
		NewRotation = TrackingSpeed > 0.0f
			? FMath::RInterpTo(PlayerController->GetControlRotation(), Desired, DeltaTime, TrackingSpeed)
			: Desired;
	}

	NewRotation.Roll = 0.0f;
	PlayerController->SetControlRotation(NewRotation);

	// negative hold = until StopForcedLook
	if (HoldDuration >= 0.0f && Elapsed >= TurnDuration + HoldDuration)
	{
		FinishLook(true);
	}
}

void UForcedLookComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FinishLook(false);

	Super::EndPlay(EndPlayReason);
}

void UForcedLookComponent::FinishLook(bool bBroadcast)
{
	if (APlayerController* PlayerController = GetPlayerController())
	{
		if (bLookLocked)
		{
			PlayerController->SetIgnoreLookInput(false);
		}

		if (bMoveLocked)
		{
			PlayerController->SetIgnoreMoveInput(false);
		}
	}

	bLookLocked = false;
	bMoveLocked = false;
	TargetComponent.Reset();

	SetComponentTickEnabled(false);

	const bool bWasActive = bActive;
	bActive = false;

	if (bBroadcast && bWasActive)
	{
		OnForcedLookFinished.Broadcast();
	}
}

FVector UForcedLookComponent::GetTargetLocation() const
{
	if (const USceneComponent* Target = TargetComponent.Get())
	{
		// GetSocketLocation falls back to the component location for an unknown / empty socket
		return TargetSocket.IsNone() ? Target->GetComponentLocation() : Target->GetSocketLocation(TargetSocket);
	}

	return TargetLocation;
}

FRotator UForcedLookComponent::GetDesiredRotation(const APlayerController* PlayerController) const
{
	const APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager;

	FVector ViewLocation;
	if (CameraManager)
	{
		ViewLocation = CameraManager->GetCameraLocation();
	}
	else if (const APawn* Pawn = PlayerController->GetPawn())
	{
		ViewLocation = Pawn->GetPawnViewLocation();
	}
	else
	{
		return PlayerController->GetControlRotation();
	}

	FRotator Desired = (TargetLocation - ViewLocation).Rotation();
	Desired.Roll = 0.0f;

	// stay inside the camera manager's pitch limits, or it would fight the look every frame
	if (CameraManager)
	{
		Desired.Pitch = FMath::ClampAngle(Desired.Pitch, CameraManager->ViewPitchMin, CameraManager->ViewPitchMax);
	}

	return Desired;
}

APlayerController* UForcedLookComponent::GetPlayerController() const
{
	return Cast<APlayerController>(GetOwner());
}

void UForcedLookComponent::CancelInspection(const APlayerController* PlayerController) const
{
	const APawn* Pawn = PlayerController->GetPawn();
	UInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UInteractionComponent>() : nullptr;

	if (Interaction && Interaction->IsInspecting())
	{
		Interaction->CancelInspect();
	}
}

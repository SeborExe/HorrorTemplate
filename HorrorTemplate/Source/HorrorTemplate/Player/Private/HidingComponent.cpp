// Copyright Epic Games, Inc. All Rights Reserved.

#include "HidingComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "FocusZoomComponent.h"
#include "HidingSpot.h"
#include "HorrorNoise.h"
#include "InteractionComponent.h"

UHidingComponent::UHidingComponent()
{
	// ticks while hidden or while the breath refills
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

bool UHidingComponent::EnterSpot(AHidingSpot* NewSpot)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	APlayerController* PlayerController = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;

	if (IsBusy() || !NewSpot || NewSpot->IsOccupied() || !PlayerController)
	{
		return false;
	}

	Spot = NewSpot;
	bHidden = true;
	bTransitioning = true;

	// controls off: no walking, no interacting (E / Esc leave, routed by the pawn)
	PlayerController->SetIgnoreMoveInput(true);
	if (UInteractionComponent* Interaction = Character->FindComponentByClass<UInteractionComponent>())
	{
		Interaction->SetInteractionBlocked(true);
	}

	Character->UnCrouch();

	// zoom follows the spot's camera now
	if (UFocusZoomComponent* Zoom = Character->FindComponentByClass<UFocusZoomComponent>())
	{
		Zoom->SetZooming(false);
		Zoom->SetZoomCamera(NewSpot->GetHideCamera());
	}

	// the player's current view (before the pawn moves): the spot's camera starts its flight from here
	FTransform FromView;
	if (const APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager)
	{
		FromView = FTransform(CameraManager->GetCameraRotation(), CameraManager->GetCameraLocation());
	}
	else if (const UCameraComponent* Camera = Character->FindComponentByClass<UCameraComponent>())
	{
		FromView = Camera->GetComponentTransform();
	}

	// the body waits, invisible, where the player will step out
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	Character->SetActorEnableCollision(false);

	const FTransform Exit = NewSpot->GetExitTransform();
	const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	Character->SetActorLocationAndRotation(Exit.GetLocation() + FVector(0.0f, 0.0f, HalfHeight), Exit.Rotator(), false, nullptr, ETeleportType::TeleportPhysics);

	SetPawnHidden(true);

	// look input keeps going to the controller (same sensitivity and settings); it is read back and clamped each tick
	LookBase = NewSpot->GetRestViewRotation();
	LookBase.Roll = 0.0f;
	PlayerController->SetControlRotation(LookBase);

	// the spot's camera takes over in the same pose, then flies in (no blend: a blend is a straight line)
	NewSpot->NotifyEntered(this, FromView);
	PlayerController->SetViewTargetWithBlend(NewSpot, 0.0f);

	SetComponentTickEnabled(true);

	OnHiddenChanged.Broadcast(true);
	return true;
}

void UHidingComponent::OnSpotEntered()
{
	bTransitioning = false;
}

void UHidingComponent::ExitSpot()
{
	AHidingSpot* CurrentSpot = Spot.Get();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	APlayerController* PlayerController = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;

	if (!bHidden || bTransitioning || bCaught || !CurrentSpot || !Character)
	{
		return;
	}

	bHidden = false;
	bTransitioning = true;
	SetHoldingBreath(false);

	// step out facing away from the furniture
	const FTransform Exit = CurrentSpot->GetExitTransform();
	if (PlayerController)
	{
		PlayerController->SetControlRotation(Exit.Rotator());
	}

	// the body stays invisible until the view is back in its head (else the blend flies through it)
	Character->SetActorEnableCollision(true);

	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}

	if (UFocusZoomComponent* Zoom = Character->FindComponentByClass<UFocusZoomComponent>())
	{
		Zoom->SetZooming(false);
		Zoom->SetZoomCamera(nullptr);
	}

	// the spot's camera flies back into the head; OnSpotExited hands the view back
	FTransform ToView(Exit.Rotator(), Character->GetPawnViewLocation());
	if (const UCameraComponent* Camera = Character->FindComponentByClass<UCameraComponent>())
	{
		ToView.SetLocation(Camera->GetComponentLocation());
	}
	CurrentSpot->NotifyExited(ToView);

	OnHiddenChanged.Broadcast(false);
}

void UHidingComponent::OnSpotExited()
{
	bTransitioning = false;
	Spot.Reset();

	SetPawnHidden(false);

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController()))
	{
		// the spot's camera is in the head now: switch without a blend
		PlayerController->SetViewTargetWithBlend(Character, 0.0f);
		PlayerController->SetIgnoreMoveInput(false);
	}

	if (UInteractionComponent* Interaction = Character->FindComponentByClass<UInteractionComponent>())
	{
		Interaction->SetInteractionBlocked(false);
	}
}

void UHidingComponent::SetCaught(const FVector& LookAt)
{
	SetHoldingBreath(false);
	SetPeeking(false);
	bCaught = true;

	// look straight at it (the tick clamps this to the spot's look limits and moves the camera)
	const AHidingSpot* CurrentSpot = Spot.Get();
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PlayerController = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (CurrentSpot && PlayerController)
	{
		const FVector From = CurrentSpot->GetHideCamera()->GetComponentLocation();
		FRotator Look = (LookAt - From).Rotation();
		Look.Roll = 0.0f;
		PlayerController->SetControlRotation(Look);
	}
}

void UHidingComponent::SetPeeking(bool bPeek)
{
	if (AHidingSpot* CurrentSpot = Spot.Get())
	{
		CurrentSpot->SetPeeking(bPeek && bHidden && !bCaught);
	}
}

void UHidingComponent::SetHoldingBreath(bool bHold)
{
	const bool bNewHolding = bHold && bHidden && !bGaspLock && !bCaught && Breath > 0.0f;
	if (bNewHolding == bHoldingBreath)
	{
		return;
	}

	bHoldingBreath = bNewHolding;
	SetComponentTickEnabled(true);
	OnBreathChanged.Broadcast(Breath, bHoldingBreath);
}

void UHidingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// look: control rotation relative to the rest view, clamped, mirrored onto the spot's camera
	if (bHidden)
	{
		const ACharacter* Character = Cast<ACharacter>(GetOwner());
		AHidingSpot* CurrentSpot = Spot.Get();
		APlayerController* PlayerController = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;

		if (CurrentSpot && PlayerController)
		{
			const FRotator Delta = (PlayerController->GetControlRotation() - LookBase).GetNormalized();
			const float Yaw = FMath::Clamp(Delta.Yaw, -CurrentSpot->GetYawLimit(), CurrentSpot->GetYawLimit());
			const float Pitch = FMath::Clamp(Delta.Pitch, -CurrentSpot->GetPitchLimit(), CurrentSpot->GetPitchLimit());

			if (!FMath::IsNearlyEqual(Yaw, Delta.Yaw) || !FMath::IsNearlyEqual(Pitch, Delta.Pitch))
			{
				PlayerController->SetControlRotation(LookBase + FRotator(Pitch, Yaw, 0.0f));
			}

			CurrentSpot->SetLook(Yaw, Pitch);
		}
	}

	const float OldBreath = Breath;

	if (bHoldingBreath)
	{
		Breath -= DeltaTime / FMath::Max(BreathHoldTime, 0.5f);

		if (Breath <= 0.0f)
		{
			// out of air: a loud gasp the monster may hear
			Breath = 0.0f;
			bHoldingBreath = false;
			bGaspLock = true;

			const AHidingSpot* CurrentSpot = Spot.Get();
			const FVector Location = CurrentSpot ? CurrentSpot->GetActorLocation() : GetOwner()->GetActorLocation();

			if (CurrentSpot && CurrentSpot->GetGaspSound())
			{
				UGameplayStatics::PlaySoundAtLocation(this, CurrentSpot->GetGaspSound(), Location);
			}

			UHorrorNoiseLibrary::ReportNoise(this, Location, GaspNoiseLoudness, GetOwner(), TEXT("Gasp"));
			OnGasp.Broadcast();
		}
	}
	else
	{
		Breath = FMath::Min(Breath + DeltaTime / FMath::Max(BreathRecoverTime, 0.5f), 1.0f);

		if (bGaspLock && Breath >= MinBreathToHold)
		{
			bGaspLock = false;
		}
	}

	if (Breath != OldBreath)
	{
		OnBreathChanged.Broadcast(Breath, bHoldingBreath);
	}

	// nothing left to do: full lungs and not hiding
	if (!bHidden && !bHoldingBreath && Breath >= 1.0f)
	{
		SetComponentTickEnabled(false);
	}
}

void UHidingComponent::SetPawnHidden(bool bHide)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	Owner->SetActorHiddenInGame(bHide);

	if (bHide)
	{
		// held items are separate actors attached to the arms
		TArray<AActor*> Attached;
		Owner->GetAttachedActors(Attached, true, true);

		HiddenActors.Reset();
		for (AActor* Actor : Attached)
		{
			if (Actor && !Actor->IsHidden())
			{
				Actor->SetActorHiddenInGame(true);
				HiddenActors.Add(Actor);
			}
		}
	}
	else
	{
		for (const TWeakObjectPtr<AActor>& Actor : HiddenActors)
		{
			if (Actor.IsValid())
			{
				Actor->SetActorHiddenInGame(false);
			}
		}
		HiddenActors.Reset();
	}
}

void UHidingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AHidingSpot* CurrentSpot = Spot.Get())
	{
		CurrentSpot->ForceEmpty();
	}

	Super::EndPlay(EndPlayReason);
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "HidingSpot.h"
#include "Camera/CameraComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HidingComponent.h"
#include "HorrorNoise.h"

#define LOCTEXT_NAMESPACE "HidingSpot"

AHidingSpot::AHidingSpot()
{
	// ticks while occupied (look, peek) or while the doors swing
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpotMesh"));
	SpotMesh->SetupAttachment(Root);

	DoorA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorA"));
	DoorA->SetupAttachment(Root);

	DoorB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorB"));
	DoorB->SetupAttachment(Root);

	HideCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("HideCamera"));
	HideCamera->SetupAttachment(Root);
	HideCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	HideCamera->bUsePawnControlRotation = false;
	HideCamera->SetFieldOfView(90.0f);

	PeekPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PeekPoint"));
	PeekPoint->SetupAttachment(Root);
	PeekPoint->SetRelativeLocation(FVector(20.0f, 0.0f, 150.0f));

	ExitPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(Root);
	ExitPoint->SetRelativeLocation(FVector(90.0f, 0.0f, 0.0f));
	ExitPoint->ArrowColor = FColor(80, 200, 255);

	HideText = LOCTEXT("Hide", "Hide");
}

void AHidingSpot::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// editor poses are the rest poses
	DoorAClosed = DoorA->GetRelativeRotation().Quaternion();
	DoorBClosed = DoorB->GetRelativeRotation().Quaternion();
	CameraRestLocation = HideCamera->GetRelativeLocation();
	CameraRestRotation = HideCamera->GetRelativeRotation();
}

FText AHidingSpot::GetInteractionText_Implementation() const
{
	if (IsLocked())
	{
		return Super::GetInteractionText_Implementation();
	}

	return HideText.IsEmpty() ? InteractionText : HideText;
}

bool AHidingSpot::IsInteractionAvailable_Implementation() const
{
	return !IsOccupied();
}

void AHidingSpot::PerformInteract(APlayerController* InteractingController)
{
	const APawn* Pawn = InteractingController ? InteractingController->GetPawn() : nullptr;
	UHidingComponent* Hider = Pawn ? Pawn->FindComponentByClass<UHidingComponent>() : nullptr;

	if (Hider && !IsOccupied())
	{
		Hider->EnterSpot(this);
	}

	Super::PerformInteract(InteractingController);
}

FTransform AHidingSpot::GetExitTransform() const
{
	return FTransform(FRotator(0.0f, ExitPoint->GetComponentRotation().Yaw, 0.0f), ExitPoint->GetComponentLocation());
}

void AHidingSpot::NotifyEntered(UHidingComponent* Hider)
{
	Occupant = Hider;

	// fresh view every time
	LookYaw = 0.0f;
	LookPitch = 0.0f;
	PeekAlpha = 0.0f;
	bPeeking = false;
	HideCamera->SetRelativeLocationAndRotation(CameraRestLocation, CameraRestRotation);

	if (EnterSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, EnterSound, GetActorLocation());
	}

	UHorrorNoiseLibrary::ReportNoise(this, GetActorLocation(), EnterNoiseLoudness, this, TEXT("Hiding"));

	// doors open to let the player in, then shut behind them
	SwingDoors(true);
	DoorCloseDelay = EnterTime * 0.75f;

	SetActorTickEnabled(true);
	BP_OnOccupiedChanged(true);
}

void AHidingSpot::NotifyExited()
{
	Occupant.Reset();
	bPeeking = false;

	if (ExitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExitSound, GetActorLocation());
	}

	UHorrorNoiseLibrary::ReportNoise(this, GetActorLocation(), EnterNoiseLoudness, this, TEXT("Hiding"));

	SwingDoors(true);
	DoorCloseDelay = ExitTime + 0.2f;

	SetActorTickEnabled(true);
	BP_OnOccupiedChanged(false);
}

void AHidingSpot::SetLook(float Yaw, float Pitch)
{
	LookYaw = FMath::Clamp(Yaw, -YawLimit, YawLimit);
	LookPitch = FMath::Clamp(Pitch, -PitchLimit, PitchLimit);
}

FRotator AHidingSpot::GetRestViewRotation() const
{
	return (Root->GetComponentQuat() * CameraRestRotation.Quaternion()).Rotator();
}

void AHidingSpot::SetPeeking(bool bPeek)
{
	bPeeking = bPeek && IsOccupied();
	SetActorTickEnabled(true);
}

void AHidingSpot::SwingDoors(bool bOpen)
{
	DoorTarget = bOpen ? 1.0f : 0.0f;
	DoorCloseDelay = -1.0f;
}

void AHidingSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// doors: open, wait, shut
	if (DoorCloseDelay >= 0.0f)
	{
		DoorCloseDelay -= DeltaSeconds;
		if (DoorCloseDelay < 0.0f)
		{
			DoorTarget = 0.0f;
		}
	}

	if (!FMath::IsNearlyEqual(DoorAlpha, DoorTarget))
	{
		// a quick swing: about a third of a second
		DoorAlpha = FMath::FInterpConstantTo(DoorAlpha, DoorTarget, DeltaSeconds, 3.0f);
		ApplyDoors(DoorAlpha);
	}

	// camera: peek + look, only while someone is inside (leaving keeps the last pose for the blend out)
	if (IsOccupied())
	{
		PeekAlpha = FMath::FInterpTo(PeekAlpha, bPeeking ? 1.0f : 0.0f, DeltaSeconds, PeekSpeed);

		const FVector Location = FMath::Lerp(CameraRestLocation, PeekPoint->GetRelativeLocation(), PeekAlpha);
		// yaw / pitch on top of the rest view, like a head turning (no roll)
		const FRotator Rest = GetRestViewRotation();
		const FRotator WorldView(FMath::ClampAngle(Rest.Pitch + LookPitch, -89.0f, 89.0f), Rest.Yaw + LookYaw, 0.0f);
		HideCamera->SetRelativeLocation(Location);
		HideCamera->SetWorldRotation(WorldView);
	}
	else if (FMath::IsNearlyEqual(DoorAlpha, DoorTarget) && DoorCloseDelay < 0.0f)
	{
		SetActorTickEnabled(false);
	}
}

void AHidingSpot::ApplyDoors(float Alpha)
{
	const float Eased = FMath::SmoothStep(0.0f, 1.0f, Alpha);

	if (DoorA->GetStaticMesh())
	{
		DoorA->SetRelativeRotation(DoorAClosed * FQuat(FVector::UpVector, FMath::DegreesToRadians(DoorAOpenAngle * Eased)));
	}

	if (DoorB->GetStaticMesh())
	{
		DoorB->SetRelativeRotation(DoorBClosed * FQuat(FVector::UpVector, FMath::DegreesToRadians(DoorBOpenAngle * Eased)));
	}
}

#undef LOCTEXT_NAMESPACE

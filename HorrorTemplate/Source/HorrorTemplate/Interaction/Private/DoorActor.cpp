// Copyright Epic Games, Inc. All Rights Reserved.

#include "DoorActor.h"
#include "HorrorNoise.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorCameraLibrary.h"
#include "HorrorCameraShakes.h"
#include "HorrorGameplayTags.h"

#define LOCTEXT_NAMESPACE "DoorActor"

ADoorActor::ADoorActor()
{
	// ticks only while swinging or rattling
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	DoorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DoorRoot"));
	SetRootComponent(DoorRoot);

	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(DoorRoot);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(DoorRoot);

	DoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DoorMesh"));
	DoorMesh->SetupAttachment(Hinge);

	// a closed leaf would cut the NavMesh in the doorway; AI opens doors on its way instead
	DoorMesh->SetCanEverAffectNavigation(false);

	OpenText = LOCTEXT("Open", "Open");
	CloseText = LOCTEXT("Close", "Close");
	LockedText = LOCTEXT("Locked", "Locked");

	SlamShake = UHorrorShake_Impact::StaticClass();
	RattleShake = UHorrorShake_Impact::StaticClass();
}

void ADoorActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// before BeginPlay and before any save restore: the editor rotation is "closed"
	ClosedRotation = Hinge->GetRelativeRotation();

	// starting position (game only - in the editor the hinge must stay at its closed rotation);
	// a loaded save overrides it later
	const UWorld* World = GetWorld();
	if (World && World->IsGameWorld())
	{
		TargetAlpha = FMath::Clamp(StartOpenAlpha, 0.0f, 1.0f);
		CurrentAlpha = TargetAlpha;
		OpenSign = bInvertOpenDirection ? -1.0f : 1.0f;
		ApplyRotation();
	}
}

void ADoorActor::Open(AActor* FromActor)
{
	OpenTo(1.0f, OpenTime, FromActor);
}

void ADoorActor::Close()
{
	OpenTo(0.0f, CloseTime, nullptr);
}

void ADoorActor::Toggle(AActor* FromActor)
{
	if (IsOpen())
	{
		Close();
	}
	else
	{
		Open(FromActor);
	}
}

void ADoorActor::OpenTo(float Alpha, float Time, AActor* FromActor)
{
	const float NewTarget = FMath::Clamp(Alpha, 0.0f, 1.0f);

	// the swing side is chosen only while shut, never mid-swing
	if (NewTarget > 0.0f && CurrentAlpha <= 0.0f)
	{
		ChooseSwingSide(FromActor);
	}

	const float Duration = Time >= 0.0f ? Time : (NewTarget > CurrentAlpha ? OpenTime : CloseTime);
	StartSwing(NewTarget, Duration);
}

void ADoorActor::Slam(bool bBoltAfter)
{
	if (CurrentAlpha <= 0.0f && TargetAlpha <= 0.0f)
	{
		if (bBoltAfter)
		{
			SetBolted(true);
		}
		return;
	}

	bBoltWhenShut = bBoltAfter;
	StartSwing(0.0f, SlamTime);

	PlayDoorSound(SlamSound, 1.0f);

	if (SlamShake)
	{
		UHorrorCameraLibrary::PlayCameraShakeAtLocation(this, SlamShake, DoorMesh->GetComponentLocation(), 300.0f, 1500.0f, SlamShakeScale);
	}

	BP_OnDoorSlammed();
}

void ADoorActor::SetBolted(bool bNewBolted, bool bPlaySound)
{
	if (bBolted == bNewBolted)
	{
		return;
	}

	bBolted = bNewBolted;

	if (bPlaySound)
	{
		PlayDoorSound(BoltSound, 0.2f);
	}

	BP_OnBoltedChanged(bBolted);
}

void ADoorActor::Rattle(AActor* FromActor)
{
	PlayDoorSound(LockedSound, 0.4f);

	if (RattleAngle > 0.0f && RattleTime > 0.0f)
	{
		if (IsClosed())
		{
			ChooseSwingSide(FromActor);
		}

		RattleElapsed = 0.0f;
		SetActorTickEnabled(true);
	}
}

void ADoorActor::PerformInteract(APlayerController* InteractingController)
{
	AActor* FromActor = InteractingController ? InteractingController->GetPawn() : nullptr;
	Toggle(FromActor);

	// Blueprint "Interacted" still fires
	Super::PerformInteract(InteractingController);
}

bool ADoorActor::IsInteractionRefused(const APlayerController* InteractingController) const
{
	return bBolted;
}

void ADoorActor::HandleInteractionDenied(APlayerController* InteractingController)
{
	PlayDoorSound(LockedSound, 0.4f);

	if (RattleAngle > 0.0f && RattleTime > 0.0f)
	{
		// a shut door gives towards the side it would open for this player
		if (IsClosed())
		{
			ChooseSwingSide(InteractingController ? InteractingController->GetPawn() : nullptr);
		}

		RattleElapsed = 0.0f;
		SetActorTickEnabled(true);
	}

	if (RattleShake)
	{
		UHorrorCameraLibrary::PlayCameraShake(this, RattleShake, RattleShakeScale);
	}

	Super::HandleInteractionDenied(InteractingController);
}

FText ADoorActor::GetInteractionText_Implementation() const
{
	// key lock: Locked / Use Key from the base
	if (IsLocked())
	{
		return Super::GetInteractionText_Implementation();
	}

	if (bBolted)
	{
		return BoltedText.IsEmpty() ? LockedText : BoltedText;
	}

	return IsOpen() ? CloseText : OpenText;
}

void ADoorActor::StartSwing(float NewTarget, float Duration)
{
	const bool bWasOpening = bSwinging && TargetAlpha > CurrentAlpha;
	const bool bStartsOpening = NewTarget > CurrentAlpha;

	// a scripted swing (or the tap itself) takes over from a hold
	StopHold();

	TargetAlpha = NewTarget;
	SwingStartAlpha = CurrentAlpha;
	SwingElapsed = 0.0f;

	// part of a full swing takes part of the time
	SwingDuration = Duration * FMath::Abs(TargetAlpha - SwingStartAlpha);

	if (FMath::IsNearlyEqual(TargetAlpha, CurrentAlpha))
	{
		return;
	}

	bSwinging = true;
	SetActorTickEnabled(true);

	if (bStartsOpening && !bWasOpening)
	{
		PlayDoorSound(OpenSound, 0.15f);
		HandleOpeningStarted();
	}
}

void ADoorActor::HandleOpeningStarted()
{
	BP_OnDoorOpening();
	ReportQuestEvent(HorrorTags::Event_Door_Opened, UGameplayStatics::GetPlayerPawn(this, 0));
}

void ADoorActor::HandleFullyClosed()
{
	PlayDoorSound(CloseSound, 0.3f);

	if (bBoltWhenShut)
	{
		bBoltWhenShut = false;
		SetBolted(true);
	}

	BP_OnDoorClosed();
	ReportQuestEvent(HorrorTags::Event_Door_Closed, UGameplayStatics::GetPlayerPawn(this, 0));
}

void ADoorActor::BeginHoldInteract(APlayerController* InteractingController)
{
	// locked / bolted: the normal path denies (rattle) or unlocks with the key and opens - no hold
	if (IsInteractionRefused(InteractingController) || IsLocked())
	{
		IInteractableInterface::Execute_OnInteract(this, InteractingController);
		return;
	}

	bHoldActive = true;
	bHoldEasing = false;
	HoldElapsed = 0.0f;
	HoldController = InteractingController;
	SetActorTickEnabled(true);
}

void ADoorActor::EndHoldInteract(APlayerController* InteractingController, bool bCancelled)
{
	const bool bWasTap = bHoldActive && !bHoldEasing;
	StopHold();

	// a short press: the normal interaction (Interacted, Event.Interact.Used) -> Toggle.
	// Shut -> opens, ajar or open -> closes
	if (bWasTap && !bCancelled)
	{
		IInteractableInterface::Execute_OnInteract(this, InteractingController);
	}
}

void ADoorActor::StopHold()
{
	bHoldActive = false;
	bHoldEasing = false;
	HoldController.Reset();
}

void ADoorActor::UpdateHold(float DeltaSeconds)
{
	HoldElapsed += DeltaSeconds;

	const APlayerController* PlayerController = HoldController.Get();
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn || FVector::Dist(Pawn->GetActorLocation(), Hinge->GetComponentLocation()) > MaxHoldDistance)
	{
		StopHold();
		return;
	}

	if (HoldElapsed < HoldThreshold)
	{
		return;
	}

	// the hold turns into easing: open, unless it is already fully open
	if (!bHoldEasing)
	{
		bHoldEasing = true;
		bSwinging = false;
		HoldDirection = CurrentAlpha >= 0.999f ? -1.0f : 1.0f;

		if (HoldDirection > 0.0f && CurrentAlpha <= 0.0f)
		{
			ChooseSwingSide(Pawn);
			HandleOpeningStarted();
		}

		PlayDoorSound(CreakSound, 0.1f);
	}

	CurrentAlpha = FMath::Clamp(CurrentAlpha + HoldDirection * PeekSpeed * DeltaSeconds, 0.0f, 1.0f);
	TargetAlpha = CurrentAlpha;

	// reached an end: the hold has nothing left to do (the release then does nothing either)
	if (HoldDirection < 0.0f && CurrentAlpha <= 0.0f)
	{
		bHoldActive = false;
		bHoldEasing = false;
		HandleFullyClosed();
	}
	else if (HoldDirection > 0.0f && CurrentAlpha >= 1.0f)
	{
		bHoldActive = false;
		bHoldEasing = false;
	}
}

void ADoorActor::ChooseSwingSide(const AActor* FromActor)
{
	float Side = 1.0f;

	if (bOpenAwayFromPlayer)
	{
		const AActor* Opener = FromActor ? FromActor : UGameplayStatics::GetPlayerPawn(this, 0);
		if (Opener)
		{
			// the leaf's face normal, whatever axis the mesh was modelled along: the shut leaf runs from
			// the hinge to its centre (W); a positive yaw swings it towards Up x W
			const FVector HingeLocation = Hinge->GetComponentLocation();
			const FVector Up = Hinge->GetUpVector();
			FVector Width = FVector::VectorPlaneProject(DoorMesh->Bounds.Origin - HingeLocation, Up);
			if (!Width.Normalize())
			{
				// mesh centred on the hinge: fall back to the actor's right = leaf direction
				Width = DoorRoot->GetRightVector();
			}

			const FVector SwingNormal = FVector::CrossProduct(Up, Width);
			const FVector ToOpener = Opener->GetActorLocation() - HingeLocation;

			// opener on the side a positive yaw swings to -> swing the other way
			Side = FVector::DotProduct(ToOpener, SwingNormal) >= 0.0 ? -1.0f : 1.0f;
		}
	}

	OpenSign = bInvertOpenDirection ? -Side : Side;
}

void ADoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bHoldActive)
	{
		UpdateHold(DeltaSeconds);
	}

	if (bSwinging)
	{
		SwingElapsed += DeltaSeconds;

		const float T = SwingDuration > 0.0f ? FMath::Clamp(SwingElapsed / SwingDuration, 0.0f, 1.0f) : 1.0f;
		CurrentAlpha = FMath::Lerp(SwingStartAlpha, TargetAlpha, FMath::InterpEaseInOut(0.0f, 1.0f, T, SwingEaseExponent));

		if (T >= 1.0f)
		{
			bSwinging = false;
			CurrentAlpha = TargetAlpha;

			if (CurrentAlpha <= 0.0f)
			{
				HandleFullyClosed();
			}
		}
	}

	float Rattle = 0.0f;
	if (RattleElapsed >= 0.0f)
	{
		RattleElapsed += DeltaSeconds;

		if (RattleElapsed < RattleTime)
		{
			// RattleCount tugs: each pulls out fast (first 25 %) and knocks back against the latch,
			// a little weaker than the one before
			const int32 Count = FMath::Max(RattleCount, 1);
			const float TugTime = RattleTime / Count;
			const int32 Tug = FMath::Min(FMath::FloorToInt(RattleElapsed / TugTime), Count - 1);
			const float P = (RattleElapsed - Tug * TugTime) / TugTime;

			const float Shape = P < 0.25f
				? FMath::Sin(P / 0.25f * UE_HALF_PI)                        // pull out
				: FMath::Square(1.0f - (P - 0.25f) / 0.75f);             // snap back, settling
			const float Strength = 1.0f - 0.25f * Tug;

			Rattle = Shape * Strength * RattleAngle * OpenSign;
		}
		else
		{
			RattleElapsed = -1.0f;
		}
	}

	ApplyRotation(Rattle);

	if (!bSwinging && RattleElapsed < 0.0f && !bHoldActive)
	{
		SetActorTickEnabled(false);
	}
}

void ADoorActor::ApplyRotation(float RattleOffset)
{
	const float Yaw = OpenSign * OpenAngle * CurrentAlpha + RattleOffset;
	Hinge->SetRelativeRotation(ClosedRotation + FRotator(0.0f, Yaw, 0.0f));
}

void ADoorActor::PlayDoorSound(USoundBase* Sound, float NoiseLoudness) const
{
	const FVector Location = DoorMesh->GetComponentLocation();

	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location);
	}

	if (NoiseLoudness * DoorNoiseScale > 0.0f)
	{
		UHorrorNoiseLibrary::ReportNoise(this, Location, NoiseLoudness * DoorNoiseScale, const_cast<ADoorActor*>(this), TEXT("Door"));
	}
}

void ADoorActor::OnSaveDataLoaded_Implementation()
{
	// snap into the saved state, no sounds or events
	StopHold();
	bSwinging = false;
	bBoltWhenShut = false;
	RattleElapsed = -1.0f;
	CurrentAlpha = FMath::Clamp(TargetAlpha, 0.0f, 1.0f);
	ApplyRotation();
	SetActorTickEnabled(false);

	// Blueprint "State Restored"
	Super::OnSaveDataLoaded_Implementation();
}

#undef LOCTEXT_NAMESPACE

// Copyright Epic Games, Inc. All Rights Reserved.

#include "HidingSpot.h"
#include "Camera/CameraComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HidingComponent.h"
#include "HorrorNoise.h"

#define LOCTEXT_NAMESPACE "HidingSpot"

namespace HidingSpotPrivate
{
	static TAutoConsoleVariable<int32> CVarDebugPath(
		TEXT("Horror.Hiding.DebugPath"), 0,
		TEXT("1 = draw the camera flight path when entering / leaving a hiding spot (5 s)"));
}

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

	EntryPoint = CreateDefaultSubobject<USceneComponent>(TEXT("EntryPoint"));
	EntryPoint->SetupAttachment(Root);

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

	// which door is on the left / right of the view (leaning out pushes that one)
	const FVector RestCamera = GetRestViewTransform().GetLocation();
	FVector RestRight = FRotationMatrix(GetRestViewRotation()).GetScaledAxis(EAxis::Y);
	RestRight.Z = 0.0f;
	RestRight = RestRight.GetSafeNormal();

	DoorASide = DoorA->GetStaticMesh() ? FMath::Sign(FVector::DotProduct(DoorA->Bounds.Origin - RestCamera, RestRight)) : 0.0f;
	DoorBSide = DoorB->GetStaticMesh() ? FMath::Sign(FVector::DotProduct(DoorB->Bounds.Origin - RestCamera, RestRight)) : 0.0f;
}

float AHidingSpot::GetLeanSide() const
{
	return FMath::Clamp(LookYaw / FMath::Max(FMath::Max(YawLimit, PeekYawLimit), 1.0f), -1.0f, 1.0f);
}

float AHidingSpot::GetPeekExposure() const
{
	if (Phase != EPhase::Inside || PeekAlpha <= 0.05f)
	{
		return 0.0f;
	}

	const float Lean = FMath::Abs(GetLeanSide());
	return FMath::Clamp(FMath::Min(PeekAlpha, PeekReach) * FMath::Lerp(PeekExposure, LeanExposure, Lean), 0.0f, 1.0f);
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

void AHidingSpot::NotifyEntered(UHidingComponent* Hider, const FTransform& FromView)
{
	Occupant = Hider;
	Phase = EPhase::Entering;

	// fresh view every time; the camera starts exactly where the player's eyes are
	LookYaw = 0.0f;
	LookPitch = 0.0f;
	PeekAlpha = 0.0f;
	bPeeking = false;
	BeginFlight(FromView, GetRestViewTransform(), EnterTime, /*bOutsideIsStart*/ true);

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

void AHidingSpot::NotifyExited(const FTransform& ToView)
{
	Phase = EPhase::Exiting;
	bPeeking = false;

	// from wherever the player was looking (and peeking) back into their head
	BeginFlight(HideCamera->GetComponentTransform(), ToView, ExitTime, /*bOutsideIsStart*/ false);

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

FVector AHidingSpot::GetInspectLocation() const
{
	return ExitPoint->GetComponentLocation();
}

void AHidingSpot::BeginInspect(float InDoorAlpha)
{
	DoorTarget = FMath::Clamp(InDoorAlpha, 0.0f, 1.0f);
	DoorCloseDelay = -1.0f;
	DoorSwingSpeed = 1.5f; // a slow, careful opening
	SetActorTickEnabled(true);
	BP_OnInspected(true);
}

void AHidingSpot::EndInspect()
{
	DoorTarget = 0.0f;
	DoorCloseDelay = -1.0f;
	DoorSwingSpeed = 2.0f;
	SetActorTickEnabled(true);
	BP_OnInspected(false);
}

void AHidingSpot::OpenWide()
{
	DoorTarget = 1.0f;
	DoorCloseDelay = -1.0f;
	DoorSwingSpeed = 8.0f; // yanked open
	SetActorTickEnabled(true);
	BP_OnOpenedWide();
}

void AHidingSpot::ForceEmpty()
{
	Phase = EPhase::Empty;
	Occupant.Reset();
	bPeeking = false;
	SetActorTickEnabled(true);
}

FTransform AHidingSpot::GetCameraParentTransform() const
{
	const USceneComponent* Parent = HideCamera->GetAttachParent();
	return Parent ? Parent->GetComponentTransform() : GetActorTransform();
}

FTransform AHidingSpot::GetRestViewTransform() const
{
	return FTransform(GetRestViewRotation(), GetCameraParentTransform().TransformPosition(CameraRestLocation));
}

FVector AHidingSpot::GetPeekLocationInCameraSpace() const
{
	// PeekPoint may hang under another component than the camera: go through world space
	return GetCameraParentTransform().InverseTransformPosition(PeekPoint->GetComponentLocation());
}

FVector AHidingSpot::GetEntryLocation() const
{
	// placed: use it
	if (FVector::DistSquared(EntryPoint->GetComponentLocation(), GetActorLocation()) > 1.0f)
	{
		return EntryPoint->GetComponentLocation();
	}

	// not placed: a point just outside, on the way from the hiding camera to ExitPoint, at the camera's
	// height (bed: low in front of the side; wardrobe: in front of the doors at eye height)
	const FVector Camera = GetRestViewTransform().GetLocation();
	const FVector Exit = ExitPoint->GetComponentLocation();
	const FVector Flat = FMath::Lerp(Camera, Exit, AutoEntryFraction);
	return FVector(Flat.X, Flat.Y, Camera.Z);
}

void AHidingSpot::BeginFlight(const FTransform& From, const FTransform& To, float Duration, bool bOutsideIsStart)
{
	FlightStartRotation = From.GetRotation();
	FlightEndRotation = To.GetRotation();
	FlightElapsed = 0.0f;
	FlightDuration = FMath::Max(Duration, 0.05f);

	FlightPoints.Reset();
	FlightDistances.Reset();

	const FVector Start = From.GetLocation();
	const FVector End = To.GetLocation();

	if (!bCurvedFlight)
	{
		FlightPoints = { Start, End };
	}
	else
	{
		// outside view <-> EntryPoint: a quadratic curve whose control point is the outside view moved to
		// EntryPoint's height - it leaves the head going straight down (or arrives from straight below),
		// so it never sweeps diagonally across the furniture
		const FVector Entry = GetEntryLocation();
		const FVector Outside = bOutsideIsStart ? Start : End;
		const FVector Inside = bOutsideIsStart ? End : Start;
		const FVector Control(Outside.X, Outside.Y, Entry.Z);

		constexpr int32 CurveSteps = 16;
		TArray<FVector> Curve; // outside -> entry
		for (int32 Step = 0; Step <= CurveSteps; ++Step)
		{
			const float T = static_cast<float>(Step) / CurveSteps;
			const float U = 1.0f - T;
			Curve.Add(U * U * Outside + 2.0f * U * T * Control + T * T * Entry);
		}

		if (bOutsideIsStart)
		{
			FlightPoints = Curve;
			FlightPoints.Add(Inside);
		}
		else
		{
			FlightPoints.Add(Inside);
			for (int32 Index = Curve.Num() - 1; Index >= 0; --Index)
			{
				FlightPoints.Add(Curve[Index]);
			}
		}
	}

	float Total = 0.0f;
	for (int32 Index = 0; Index < FlightPoints.Num(); ++Index)
	{
		if (Index > 0)
		{
			Total += FVector::Dist(FlightPoints[Index - 1], FlightPoints[Index]);
		}
		FlightDistances.Add(Total);
	}

#if ENABLE_DRAW_DEBUG
	if (HidingSpotPrivate::CVarDebugPath.GetValueOnGameThread() > 0)
	{
		for (int32 Index = 1; Index < FlightPoints.Num(); ++Index)
		{
			DrawDebugLine(GetWorld(), FlightPoints[Index - 1], FlightPoints[Index], FColor::Cyan, false, 5.0f, SDPG_Foreground, 1.0f);
		}
		if (bCurvedFlight)
		{
			DrawDebugSphere(GetWorld(), GetEntryLocation(), 6.0f, 8, FColor::Yellow, false, 5.0f, SDPG_Foreground);
		}
	}
#endif

	HideCamera->SetWorldLocationAndRotation(Start, FlightStartRotation);
}

bool AHidingSpot::UpdateFlight(float DeltaSeconds)
{
	FlightElapsed += DeltaSeconds;
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(FlightElapsed / FlightDuration, 0.0f, 1.0f));

	// even speed along the sampled path
	FVector Location = FlightPoints.Num() > 0 ? FlightPoints.Last() : HideCamera->GetComponentLocation();
	if (FlightPoints.Num() > 1)
	{
		const float Distance = Alpha * FlightDistances.Last();
		for (int32 Index = 1; Index < FlightPoints.Num(); ++Index)
		{
			if (Distance <= FlightDistances[Index] || Index == FlightPoints.Num() - 1)
			{
				const float Segment = FlightDistances[Index] - FlightDistances[Index - 1];
				const float SegmentAlpha = Segment > KINDA_SMALL_NUMBER ? FMath::Clamp((Distance - FlightDistances[Index - 1]) / Segment, 0.0f, 1.0f) : 1.0f;
				Location = FMath::Lerp(FlightPoints[Index - 1], FlightPoints[Index], SegmentAlpha);
				break;
			}
		}
	}

	FRotator Rotation = FQuat::Slerp(FlightStartRotation, FlightEndRotation, Alpha).Rotator();
	Rotation.Roll = 0.0f;

	HideCamera->SetWorldLocationAndRotation(Location, Rotation);
	return FlightElapsed >= FlightDuration;
}

void AHidingSpot::SetLook(float Yaw, float Pitch)
{
	LookYaw = FMath::Clamp(Yaw, -GetYawLimit(), GetYawLimit());
	LookPitch = FMath::Clamp(Pitch, -GetPitchLimit(), GetPitchLimit());
}

FRotator AHidingSpot::GetRestViewRotation() const
{
	return (GetCameraParentTransform().GetRotation() * CameraRestRotation.Quaternion()).Rotator();
}

void AHidingSpot::SetPeeking(bool bPeek)
{
	bPeeking = bPeek && Phase == EPhase::Inside;
	SetActorTickEnabled(true);
}

void AHidingSpot::SwingDoors(bool bOpen)
{
	DoorTarget = bOpen ? 1.0f : 0.0f;
	DoorCloseDelay = -1.0f;
	DoorSwingSpeed = 3.0f;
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

	const bool bDoorsMoving = !FMath::IsNearlyEqual(DoorAlpha, DoorTarget);
	if (bDoorsMoving)
	{
		// a quick swing: about a third of a second (slower while AI looks in)
		DoorAlpha = FMath::FInterpConstantTo(DoorAlpha, DoorTarget, DeltaSeconds, DoorSwingSpeed);
	}

	// camera flights in / out
	if (Phase == EPhase::Entering || Phase == EPhase::Exiting)
	{
		PeekAlpha = FMath::FInterpTo(PeekAlpha, 0.0f, DeltaSeconds, PeekSpeed);
		ApplyDoors(DoorAlpha);

		if (UpdateFlight(DeltaSeconds))
		{
			UHidingComponent* Hider = Occupant.Get();

			if (Phase == EPhase::Entering)
			{
				Phase = EPhase::Inside;
				if (Hider)
				{
					Hider->OnSpotEntered();
				}
			}
			else
			{
				Phase = EPhase::Empty;
				Occupant.Reset();
				if (Hider)
				{
					Hider->OnSpotExited();
				}
			}
		}
		return;
	}

	// camera: peek + look while inside
	if (Phase == EPhase::Inside)
	{
		PeekAlpha = FMath::FInterpTo(PeekAlpha, bPeeking ? 1.0f : 0.0f, DeltaSeconds, PeekSpeed);

		// doors first (peeking pushes them ajar, leaning pushes one further), then see how close the camera
		// may get to the peek point - shifted sideways towards where the player looks
		ApplyDoors(DoorAlpha);

		FVector LeanRight = FRotationMatrix(GetRestViewRotation()).GetScaledAxis(EAxis::Y);
		LeanRight.Z = 0.0f;
		const FVector PeekTarget = PeekPoint->GetComponentLocation() + LeanRight.GetSafeNormal() * GetLeanSide() * PeekSideShift;

		PeekReach = PeekAlpha > KINDA_SMALL_NUMBER ? ComputePeekReach(PeekTarget) : 1.0f;

		const FVector PeekLocation = GetCameraParentTransform().InverseTransformPosition(PeekTarget);
		const FVector Location = FMath::Lerp(CameraRestLocation, PeekLocation, FMath::Min(PeekAlpha, PeekReach));
		// yaw / pitch on top of the rest view, like a head turning (no roll)
		const FRotator Rest = GetRestViewRotation();
		const FRotator WorldView(FMath::ClampAngle(Rest.Pitch + LookPitch, -89.0f, 89.0f), Rest.Yaw + LookYaw, 0.0f);
		HideCamera->SetRelativeLocation(Location);
		HideCamera->SetWorldRotation(WorldView);
	}
	else
	{
		// left: let go of the doors' peek crack too
		PeekAlpha = FMath::FInterpTo(PeekAlpha, 0.0f, DeltaSeconds, PeekSpeed);
		ApplyDoors(DoorAlpha);

		if (!bDoorsMoving && PeekAlpha < 0.001f && DoorCloseDelay < 0.0f)
		{
			PeekAlpha = 0.0f;
			ApplyDoors(DoorAlpha);
			SetActorTickEnabled(false);
		}
	}
}

float AHidingSpot::ComputePeekReach(const FVector& Target) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 1.0f;
	}

	const FVector Start = GetRestViewTransform().GetLocation();
	const FVector End = Target;
	const float Length = FVector::Dist(Start, End);
	if (Length < 1.0f)
	{
		return 1.0f;
	}

	// the furniture's own collision is often one hull around the whole piece, with the camera inside it:
	// ignore it, only the doors and the rest of the world limit the peek
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HidingPeek), false);
	Params.AddIgnoredComponent(SpotMesh.Get());

	// a sphere the size of the clearance: the camera keeps that far from the doors and their edges
	FHitResult Hit;
	if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(PeekClearance), Params))
	{
		if (!Hit.bStartPenetrating)
		{
			return FMath::Clamp(Hit.Time, 0.0f, 1.0f);
		}

		// the rest pose itself is tight (under a bed): a line with the clearance taken off instead
		const FVector Direction = (End - Start) / Length;
		if (World->LineTraceSingleByChannel(Hit, Start, End + Direction * PeekClearance, ECC_Visibility, Params))
		{
			return FMath::Clamp((Hit.Distance - PeekClearance) / Length, 0.0f, 1.0f);
		}
	}

	return 1.0f;
}

void AHidingSpot::ApplyDoors(float Alpha)
{
	const float Eased = FMath::SmoothStep(0.0f, 1.0f, Alpha);

	// swing (enter / exit) + a crack while peeking + the door on the side the player leans to, pushed further
	const float Lean = (Phase == EPhase::Inside) ? GetLeanSide() : 0.0f;
	const float LeanA = FMath::Max(Lean * DoorASide, 0.0f) * PeekLookDoorAngle;
	const float LeanB = FMath::Max(Lean * DoorBSide, 0.0f) * PeekLookDoorAngle;
	const float AngleA = DoorAOpenAngle * Eased + FMath::Sign(DoorAOpenAngle) * (PeekDoorAngle + LeanA) * PeekAlpha;
	const float AngleB = DoorBOpenAngle * Eased + FMath::Sign(DoorBOpenAngle) * (PeekDoorAngle + LeanB) * PeekAlpha;

	if (DoorA->GetStaticMesh())
	{
		DoorA->SetRelativeRotation(DoorAClosed * FQuat(FVector::UpVector, FMath::DegreesToRadians(FMath::Clamp(AngleA, -FMath::Abs(DoorAOpenAngle), FMath::Abs(DoorAOpenAngle)))));
	}

	if (DoorB->GetStaticMesh())
	{
		DoorB->SetRelativeRotation(DoorBClosed * FQuat(FVector::UpVector, FMath::DegreesToRadians(FMath::Clamp(AngleB, -FMath::Abs(DoorBOpenAngle), FMath::Abs(DoorBOpenAngle)))));
	}
}

#undef LOCTEXT_NAMESPACE

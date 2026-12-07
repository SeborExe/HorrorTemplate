// Copyright Epic Games, Inc. All Rights Reserved.

#include "HeadBobComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

UHeadBobComponent::UHeadBobComponent()
{
	// per frame: the bob follows the camera every frame. Enabled only for the local player in BeginPlay
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// after movement, so the speed is this frame's
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UHeadBobComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	Camera = Character->FindComponentByClass<UCameraComponent>();
	Character->LandedDelegate.AddUniqueDynamic(this, &ThisClass::HandleLanded);

	// the pawn may be possessed after BeginPlay, so don't test IsLocallyControlled here;
	// TickComponent skips pawns that aren't player controlled
	SetComponentTickEnabled(Camera != nullptr);
}

void UHeadBobComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACharacter* Character = GetCharacter())
	{
		Character->LandedDelegate.RemoveDynamic(this, &ThisClass::HandleLanded);
	}

	if (Camera)
	{
		Camera->ClearAdditiveOffset();
	}

	Super::EndPlay(EndPlayReason);
}

void UHeadBobComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = GetCharacter();
	if (!Character || !Camera || !Character->IsLocallyControlled())
	{
		return;
	}

	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const bool bOnGround = Movement && Movement->IsMovingOnGround();
	const FVector Velocity = Character->GetVelocity();

	if (Movement && Movement->IsFalling())
	{
		LastFallSpeed = FMath::Max(LastFallSpeed, static_cast<float>(-Velocity.Z));
	}

	const float Speed = bOnGround ? static_cast<float>(Velocity.Size2D()) : 0.0f;
	const bool bMoving = Speed > MinMoveSpeed;

	// 0 at walk speed, 1 at sprint speed
	const float SpeedRange = FMath::Max(ReferenceSprintSpeed - ReferenceWalkSpeed, 1.0f);
	SprintAlpha = FMath::Clamp((Speed - ReferenceWalkSpeed) / SpeedRange, 0.0f, 1.0f);

	// slower than walking also bobs less
	const float TargetBlend = bMoving ? FMath::Clamp(Speed / ReferenceWalkSpeed, 0.0f, 1.0f) : 0.0f;
	MoveBlend = FMath::FInterpTo(MoveBlend, TargetBlend, DeltaTime, BlendSpeed);

	// advance the stride; a step lands every PI, at the bob's low point
	if (bMoving)
	{
		const float StepLength = FMath::Lerp(WalkStepLength, SprintStepLength, SprintAlpha);
		const float OldPhase = Phase;
		Phase += Speed * DeltaTime / StepLength * PI;

		if (FMath::FloorToInt(Phase / PI) != FMath::FloorToInt(OldPhase / PI))
		{
			PlayFootstep(FMath::Lerp(WalkFootstepVolume, SprintFootstepVolume, SprintAlpha), SprintAlpha);
		}

		// keep the number small; 2 PI = two steps, so the step test above still works
		Phase = FMath::Fmod(Phase, 2.0f * PI);
	}

	CurrentLandingDip = FMath::FInterpTo(CurrentLandingDip, 0.0f, DeltaTime, LandingRecoverySpeed);

	const float Scale = bBobEnabled ? BobScale * MoveBlend : 0.0f;
	const float TwiceCos = FMath::Cos(2.0f * Phase); // 1 at each step
	const float Side = FMath::Sin(Phase);            // one side per step

	const float Vertical = -FMath::Lerp(WalkVerticalAmplitude, SprintVerticalAmplitude, SprintAlpha) * TwiceCos * Scale - CurrentLandingDip;
	const float Sway = FMath::Lerp(WalkSwayAmplitude, SprintSwayAmplitude, SprintAlpha) * Side * Scale;
	const float Roll = FMath::Lerp(WalkRollAmplitude, SprintRollAmplitude, SprintAlpha) * Side * Scale;
	const float Pitch = -FMath::Lerp(WalkPitchAmplitude, SprintPitchAmplitude, SprintAlpha) * TwiceCos * Scale;

	// camera local space: X forward, Y right, Z up
	const FTransform Offset(FRotator(Pitch, 0.0f, Roll), FVector(0.0f, Sway, Vertical));

	Camera->ClearAdditiveOffset();
	Camera->AddAdditiveOffset(Offset, 0.0f);
}

void UHeadBobComponent::HandleLanded(const FHitResult& Hit)
{
	const ACharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled())
	{
		return;
	}

	const float FallSpeed = FMath::Max(LastFallSpeed, static_cast<float>(-Character->GetVelocity().Z));
	LastFallSpeed = 0.0f;

	CurrentLandingDip = FMath::Max(CurrentLandingDip, LandingDip * FMath::Clamp(FallSpeed / LandingDipFallSpeed, 0.0f, 1.0f));

	PlayFootstep(LandingFootstepVolume, 1.0f);
}

void UHeadBobComponent::PlayFootstep(float Volume, float Loudness)
{
	const ACharacter* Character = GetCharacter();
	const UWorld* World = GetWorld();
	if (!Character || !World)
	{
		return;
	}

	// from the capsule centre to a bit below its bottom
	const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	const FVector Start = Character->GetActorLocation();
	const FVector End = Start - FVector(0.0f, 0.0f, HalfHeight + FloorTraceDistance);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HeadBobFootstep), false, Character);
	Params.bReturnPhysicalMaterial = true;

	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return;
	}

	const EPhysicalSurface Surface = UGameplayStatics::GetSurfaceType(Hit);

	const TObjectPtr<USoundBase>* Found = FootstepSounds.Find(Surface);
	USoundBase* Sound = (Found && *Found) ? Found->Get() : DefaultFootstepSound.Get();

	if (Sound && Volume > 0.0f)
	{
		const float Pitch = 1.0f + FMath::FRandRange(-PitchVariation, PitchVariation);
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.ImpactPoint, Volume, Pitch);
	}

	OnFootstep.Broadcast(Surface, Hit.ImpactPoint, Loudness);
}

ACharacter* UHeadBobComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

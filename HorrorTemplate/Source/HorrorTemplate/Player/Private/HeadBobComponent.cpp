// Copyright Epic Games, Inc. All Rights Reserved.

#include "HeadBobComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HorrorNoise.h"
#include "FearComponent.h"
#include "HorrorSettings.h"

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
	FearSource = Character->FindComponentByClass<UFearComponent>();
	Character->LandedDelegate.AddUniqueDynamic(this, &ThisClass::HandleLanded);

	// empty footstep slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::FillArray(FootstepVariants, &UHorrorProjectSettings::FootstepWalkSounds);
	HorrorDefaultSounds::FillArray(SprintFootstepVariants, &UHorrorProjectSettings::FootstepSprintSounds);
	HorrorDefaultSounds::Fill(LandingFootstepSound, &UHorrorProjectSettings::FootstepLandingSound);

	// the camera sits on the arms mesh: lowering that keeps the arms in view while crouched
	ViewRoot = Camera ? Camera->GetAttachParent() : nullptr;
	if (ViewRoot == Character->GetRootComponent())
	{
		ViewRoot = Camera; // camera straight on the capsule: lower the camera itself
	}
	if (ViewRoot)
	{
		ViewRootBaseLocation = ViewRoot->GetRelativeLocation();
	}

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

	if (ViewRoot)
	{
		ViewRoot->SetRelativeLocation(ViewRootBaseLocation);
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
			const float CrouchScale = Character->bIsCrouched ? CrouchFootstepScale : 1.0f;
			PlayFootstep(FMath::Lerp(WalkFootstepVolume, SprintFootstepVolume, SprintAlpha) * CrouchScale, FMath::Lerp(WalkNoiseLoudness, 1.0f, SprintAlpha) * CrouchScale,
				/*bSprint*/ SprintAlpha > 0.5f && !Character->bIsCrouched, /*bLanding*/ false);
		}

		// keep the number small; 2 PI = two steps, so the step test above still works
		Phase = FMath::Fmod(Phase, 2.0f * PI);
	}

	CurrentLandingDip = FMath::FInterpTo(CurrentLandingDip, 0.0f, DeltaTime, LandingRecoverySpeed);

	// crouch: lower the arms + camera in world space (the parent's Z is the character's up)
	const bool bCrouched = Character->bIsCrouched;
	const float TargetDrop = bCrouched ? CrouchViewDrop : 0.0f;
	if (ViewRoot && !FMath::IsNearlyEqual(CurrentCrouchDrop, TargetDrop, 0.01f))
	{
		CurrentCrouchDrop = FMath::FInterpTo(CurrentCrouchDrop, TargetDrop, DeltaTime, CrouchTransitionSpeed);

		const FVector WorldDown = Character->GetActorUpVector() * -CurrentCrouchDrop;
		const FVector LocalDown = ViewRoot->GetAttachParent()
			? ViewRoot->GetAttachParent()->GetComponentTransform().InverseTransformVectorNoScale(WorldDown)
			: WorldDown;
		ViewRoot->SetRelativeLocation(ViewRootBaseLocation + LocalDown);
	}

	// breathing: out of breath from sprinting, faster and deeper with fear
	const bool bSprinting = bMoving && SprintAlpha > 0.5f;
	Exertion = bSprinting
		? FMath::Min(Exertion + DeltaTime / ExertionBuildTime, 1.0f)
		: FMath::Max(Exertion - DeltaTime / ExertionRecoveryTime, 0.0f);

	const float FearLevel = FearSource ? FearSource->GetFear() * FearBreathInfluence : 0.0f;
	BreathIntensity = FMath::FInterpTo(BreathIntensity, FMath::Clamp(FMath::Max(FearLevel, Exertion), 0.0f, 1.0f), DeltaTime, 1.5f);

	BreathPhase = FMath::Fmod(BreathPhase + DeltaTime * FMath::Lerp(CalmBreathRate, HeavyBreathRate, BreathIntensity) * 2.0f * PI, 2.0f * PI);

	const float BreathScale = bBobEnabled ? BobScale * FMath::Lerp(1.0f, MovingBreathScale, MoveBlend) : 0.0f;
	const float Breath = FMath::Sin(BreathPhase) * BreathScale;
	const float BreathRise = FMath::Lerp(CalmBreathAmplitude, HeavyBreathAmplitude, BreathIntensity) * Breath;
	const float BreathNod = FMath::Lerp(CalmBreathPitch, HeavyBreathPitch, BreathIntensity) * Breath;

	const float Scale = bBobEnabled ? BobScale * MoveBlend * (bCrouched ? CrouchBobScale : 1.0f) : 0.0f;
	const float TwiceCos = FMath::Cos(2.0f * Phase); // 1 at each step
	const float Side = FMath::Sin(Phase);            // one side per step

	const float Vertical = -FMath::Lerp(WalkVerticalAmplitude, SprintVerticalAmplitude, SprintAlpha) * TwiceCos * Scale - CurrentLandingDip + BreathRise;
	const float Sway = FMath::Lerp(WalkSwayAmplitude, SprintSwayAmplitude, SprintAlpha) * Side * Scale;
	const float Roll = FMath::Lerp(WalkRollAmplitude, SprintRollAmplitude, SprintAlpha) * Side * Scale;
	const float Pitch = -FMath::Lerp(WalkPitchAmplitude, SprintPitchAmplitude, SprintAlpha) * TwiceCos * Scale + BreathNod;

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

	// a little hop is a step, a fall from a height is loud
	PlayFootstep(LandingFootstepVolume, FMath::Lerp(WalkNoiseLoudness, 1.0f, FMath::Clamp(FallSpeed / LandingDipFallSpeed, 0.0f, 1.0f)),
		/*bSprint*/ false, /*bLanding*/ true);
}

void UHeadBobComponent::PlayFootstep(float Volume, float Loudness, bool bSprint, bool bLanding)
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

	// the surface's own sound, else a random variant (landing / sprint / walk), else the default one
	const TObjectPtr<USoundBase>* Found = FootstepSounds.Find(Surface);
	USoundBase* Sound = (Found && *Found) ? Found->Get() : PickFootstepVariant(bSprint, bLanding);
	if (!Sound)
	{
		Sound = DefaultFootstepSound.Get();
	}

	if (Sound && Volume > 0.0f)
	{
		const float Pitch = 1.0f + FMath::FRandRange(-PitchVariation, PitchVariation);
		const float StepVolume = Volume * (1.0f + FMath::FRandRange(-VolumeVariation, VolumeVariation));
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.ImpactPoint, StepVolume, Pitch);
	}

	OnFootstep.Broadcast(Surface, Hit.ImpactPoint, Loudness);

	if (bMakeFootstepNoise)
	{
		UHorrorNoiseLibrary::ReportNoise(this, Hit.ImpactPoint, Loudness, GetOwner(), TEXT("Footstep"));
	}
}

USoundBase* UHeadBobComponent::PickFootstepVariant(bool bSprint, bool bLanding)
{
	if (bLanding && LandingFootstepSound)
	{
		return LandingFootstepSound;
	}

	const TArray<TObjectPtr<USoundBase>>& Pool = (bSprint && !SprintFootstepVariants.IsEmpty()) ? SprintFootstepVariants : FootstepVariants;
	if (Pool.IsEmpty())
	{
		return nullptr;
	}

	// random, but never the same one twice in a row
	int32 Index = FMath::RandRange(0, Pool.Num() - 1);
	if (Pool.Num() > 1 && Index == LastFootstepIndex)
	{
		Index = (Index + 1 + FMath::RandRange(0, Pool.Num() - 2)) % Pool.Num();
	}
	LastFootstepIndex = Index;

	return Pool[Index];
}

ACharacter* UHeadBobComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

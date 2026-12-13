// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorNPCAnimInstance.h"
#include "HorrorNPC.h"

void UHorrorNPCAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const AHorrorNPC* NPC = Cast<AHorrorNPC>(TryGetPawnOwner());
	if (!NPC)
	{
		LookAtAlpha = 0.0f;
		Speed = 0.0f;
		bHasLookPoint = false;
		return;
	}

	Speed = NPC->GetVelocity().Size2D();

	FVector Target;
	const bool bWantsLook = NPC->GetHeadLookTarget(Target);

	if (bWantsLook)
	{
		// a new target after looking ahead: start right there, then follow smoothly
		LookAtLocation = bHasLookPoint ? FMath::VInterpTo(LookAtLocation, Target, DeltaSeconds, LookFollowSpeed) : Target;
		bHasLookPoint = true;
	}

	LookAtAlpha = FMath::FInterpConstantTo(LookAtAlpha, bWantsLook ? 1.0f : 0.0f, DeltaSeconds, LookBlendSpeed);

	if (LookAtAlpha <= 0.0f)
	{
		bHasLookPoint = false;
	}
}

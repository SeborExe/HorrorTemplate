// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "HorrorNPCAnimInstance.generated.h"

/**
 *  Parent class for an NPC's Animation Blueprint (AHorrorNPC): head look values for a Look At node.
 *  LookAtLocation (world space) is where the head should turn; LookAtAlpha blends in and out smoothly, so the
 *  head never snaps. Wire them into a "Look At" node on the head bone (Look at Location, Alpha) before the
 *  output pose. Locomotion stays as in the copied ABP (it reads the pawn's velocity itself).
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorNPCAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	/** World location the head looks at (kept at the last target while blending out) */
	UPROPERTY(BlueprintReadOnly, Category = "NPC")
	FVector LookAtLocation = FVector::ZeroVector;

	/** 0 = head straight ahead, 1 = fully on LookAtLocation */
	UPROPERTY(BlueprintReadOnly, Category = "NPC")
	float LookAtAlpha = 0.0f;

	/** Ground speed of the pawn, for an ABP that wants it */
	UPROPERTY(BlueprintReadOnly, Category = "NPC")
	float Speed = 0.0f;

	/** How fast the head look blends in / out (alpha per second) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC", meta = (ClampMin = 0.1))
	float LookBlendSpeed = 3.0f;

	/** How fast the look point follows a moving target (higher = snappier) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NPC", meta = (ClampMin = 0.1))
	float LookFollowSpeed = 6.0f;

protected:

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:

	bool bHasLookPoint = false;
};

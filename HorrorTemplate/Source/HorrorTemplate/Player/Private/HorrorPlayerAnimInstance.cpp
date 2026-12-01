// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPlayerAnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "ItemBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"

void UHorrorPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!bHasRightHandPose && !bHasLeftHandPose)
	{
		HoldPoseAimRotation = FRotator::ZeroRotator;
		return;
	}

	const APawn* Pawn = TryGetPawnOwner();
	const USkeletalMeshComponent* MeshComp = GetSkelMeshComponent();

	if (!Pawn || !MeshComp)
	{
		HoldPoseAimRotation = FRotator::ZeroRotator;
		return;
	}

	// the hold pose points level; rotate the arm from the level view direction to the actual aim
	FRotator AimRotation = Pawn->GetBaseAimRotation();
	const FVector AimDir = AimRotation.Vector();
	AimRotation.Pitch = 0.0;
	AimRotation.Roll = 0.0;
	const FVector LevelDir = AimRotation.Vector();

	const FTransform& ComponentTransform = MeshComp->GetComponentTransform();
	const FVector AimDirCS = ComponentTransform.InverseTransformVectorNoScale(AimDir).GetSafeNormal();
	const FVector LevelDirCS = ComponentTransform.InverseTransformVectorNoScale(LevelDir).GetSafeNormal();

	HoldPoseAimRotation = FQuat::FindBetweenNormals(LevelDirCS, AimDirCS).Rotator();
}

void UHorrorPlayerAnimInstance::SetHandItem(EItemEquipHand Hand, const AItemBase* Item)
{
	switch (Hand)
	{
	case EItemEquipHand::Right:
		RightHandHoldPose = FindHoldPose(RightHandHoldPoses, Item);
		bHasRightHandPose = RightHandHoldPose != nullptr;
		break;

	case EItemEquipHand::Left:
		LeftHandHoldPose = FindHoldPose(LeftHandHoldPoses, Item);
		bHasLeftHandPose = LeftHandHoldPose != nullptr;
		break;

	case EItemEquipHand::Any:
		// two handed item: one pose from the right hand map, no separate left hand pose
		RightHandHoldPose = FindHoldPose(RightHandHoldPoses, Item);
		bHasRightHandPose = RightHandHoldPose != nullptr;
		LeftHandHoldPose = nullptr;
		bHasLeftHandPose = false;
		break;
	}
}

void UHorrorPlayerAnimInstance::ClearHandItems()
{
	RightHandHoldPose = nullptr;
	LeftHandHoldPose = nullptr;
	bHasRightHandPose = false;
	bHasLeftHandPose = false;
}

UAnimSequenceBase* UHorrorPlayerAnimInstance::FindHoldPose(const TMap<FGameplayTag, TObjectPtr<UAnimSequenceBase>>& Poses, const AItemBase* Item)
{
	if (!Item || !Item->GetItemTag().IsValid())
	{
		return nullptr;
	}

	const TObjectPtr<UAnimSequenceBase>* Pose = Poses.Find(Item->GetItemTag());
	return Pose ? Pose->Get() : nullptr;
}

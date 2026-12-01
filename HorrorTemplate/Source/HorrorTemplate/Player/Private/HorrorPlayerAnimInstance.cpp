// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPlayerAnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "ItemBase.h"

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

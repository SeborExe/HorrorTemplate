// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPlayerAnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "ItemBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Camera/CameraComponent.h"
#include "HorrorTemplateCharacter.h"
#include "HorrorMainPlayerController.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhone.h"
#include "Engine/SkinnedAsset.h"
#include "ReferenceSkeleton.h"
#include "Math/RotationMatrix.h"

void UHorrorPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();

	UpdatePhone(Pawn);

	if (!bHasRightHandPose && !bHasLeftHandPose)
	{
		HoldPoseAimRotation = FRotator::ZeroRotator;
		return;
	}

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
		ItemRightHandPose = FindHoldPose(RightHandHoldPoses, Item);
		ApplyRightHandPose();
		break;

	case EItemEquipHand::Left:
		LeftHandHoldPose = FindHoldPose(LeftHandHoldPoses, Item);
		bHasLeftHandPose = LeftHandHoldPose != nullptr;
		break;

	case EItemEquipHand::Any:
		// two handed item: one pose from the right hand map, no separate left hand pose
		ItemRightHandPose = FindHoldPose(RightHandHoldPoses, Item);
		ApplyRightHandPose();
		LeftHandHoldPose = nullptr;
		bHasLeftHandPose = false;
		break;
	}
}

void UHorrorPlayerAnimInstance::ClearHandItems()
{
	ItemRightHandPose = nullptr;
	RightHandHoldPose = nullptr;
	LeftHandHoldPose = nullptr;
	bHasRightHandPose = false;
	bHasLeftHandPose = false;
}

void UHorrorPlayerAnimInstance::UpdatePhone(const APawn* Pawn)
{
	const AHorrorTemplateCharacter* Character = Cast<AHorrorTemplateCharacter>(Pawn);
	const AHorrorMainPlayerController* PlayerController = Character ? Cast<AHorrorMainPlayerController>(Character->GetController()) : nullptr;
	const UHorrorPhoneComponent* PhoneComponent = PlayerController ? PlayerController->GetPhone() : nullptr;
	const AHorrorPhone* Phone = PhoneComponent ? PhoneComponent->GetPhone() : nullptr;

	// this frame's Grip and view (the phone actor and the camera only get there later in the frame)
	FTransform HandTarget;
	FVector ElbowTarget = FVector::ZeroVector;
	bool bExactRotation = false;
	const bool bOut = Phone && PhoneComponent->GetHandTarget(HandTarget, ElbowTarget, bExactRotation);

	PhoneIKAlpha = bOut ? PhoneComponent->GetHandIKAlpha() : 0.0f;

	if (bOut)
	{
		PhoneHandLocation = HandTarget.GetLocation();

		if (bExactRotation)
		{
			// the phone sits on a hand socket: this rotation puts it on its pose
			PhoneHandRotation = HandTarget.Rotator();
		}
		// no socket: fingers / palm where the phone wants them, whatever the hand bone's own axes are
		else if (UpdateHandBoneFrame())
		{
			const FQuat GripQuat = HandTarget.GetRotation();
			const FVector FingerWorld = GripQuat.RotateVector(Phone->GetHandFingerDirection().GetSafeNormal());
			const FVector PalmWorld = GripQuat.RotateVector(Phone->GetHandPalmDirection().GetSafeNormal());
			const FQuat DesiredFrame = FRotationMatrix::MakeFromXZ(FingerWorld, PalmWorld).ToQuat();
			PhoneHandRotation = (DesiredFrame * HandBoneFrame.Inverse()).Rotator();
		}
		else
		{
			PhoneHandRotation = HandTarget.Rotator();
		}
		PhoneElbowTarget = ElbowTarget;
	}

	if (bOut != bPhoneInHand)
	{
		bPhoneInHand = bOut;
		ApplyRightHandPose();
	}
}

bool UHorrorPlayerAnimInstance::UpdateHandBoneFrame()
{
	const USkeletalMeshComponent* MeshComp = GetSkelMeshComponent();
	const USkinnedAsset* Asset = MeshComp ? MeshComp->GetSkinnedAsset() : nullptr;

	if (bHandFrameRead && HandFrameAsset.Get() == Asset)
	{
		return bHandFrameValid;
	}

	HandFrameAsset = Asset;
	bHandFrameRead = true;
	bHandFrameValid = false;

	if (!Asset)
	{
		return false;
	}

	const FReferenceSkeleton& RefSkeleton = Asset->GetRefSkeleton();
	const TArray<FTransform>& RefPose = RefSkeleton.GetRefBonePose();

	// reference pose of a bone in component space
	auto GetRefComponentTransform = [&RefSkeleton, &RefPose](const TCHAR* BoneName, FTransform& OutTransform) -> bool
	{
		int32 BoneIndex = RefSkeleton.FindBoneIndex(FName(BoneName));
		if (BoneIndex == INDEX_NONE)
		{
			return false;
		}

		OutTransform = RefPose[BoneIndex];
		BoneIndex = RefSkeleton.GetParentIndex(BoneIndex);
		while (BoneIndex != INDEX_NONE)
		{
			OutTransform = OutTransform * RefPose[BoneIndex];
			BoneIndex = RefSkeleton.GetParentIndex(BoneIndex);
		}
		return true;
	};

	FTransform HandRef, MiddleRef, IndexRef, PinkyRef;
	if (!GetRefComponentTransform(TEXT("hand_r"), HandRef) || !GetRefComponentTransform(TEXT("middle_01_r"), MiddleRef)
		|| !GetRefComponentTransform(TEXT("index_01_r"), IndexRef) || !GetRefComponentTransform(TEXT("pinky_01_r"), PinkyRef))
	{
		return false;
	}

	// in the hand bone's space: towards the fingers, across the palm to the thumb side, and out of the palm
	// (right hand: palm normal = fingers x thumb side)
	const FVector FingerAxis = HandRef.InverseTransformVectorNoScale(MiddleRef.GetLocation() - HandRef.GetLocation()).GetSafeNormal();
	const FVector ThumbSideAxis = HandRef.InverseTransformVectorNoScale(IndexRef.GetLocation() - PinkyRef.GetLocation()).GetSafeNormal();
	const FVector PalmAxis = FVector::CrossProduct(FingerAxis, ThumbSideAxis).GetSafeNormal();

	if (FingerAxis.IsNearlyZero() || PalmAxis.IsNearlyZero())
	{
		return false;
	}

	HandBoneFrame = FRotationMatrix::MakeFromXZ(FingerAxis, PalmAxis).ToQuat();
	bHandFrameValid = true;
	return true;
}

void UHorrorPlayerAnimInstance::ApplyRightHandPose()
{
	RightHandHoldPose = bPhoneInHand ? PhoneHoldPose.Get() : ItemRightHandPose.Get();
	bHasRightHandPose = RightHandHoldPose != nullptr;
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

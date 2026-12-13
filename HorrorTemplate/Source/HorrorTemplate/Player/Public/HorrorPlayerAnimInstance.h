// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "ItemTypes.h"
#include "HorrorPlayerAnimInstance.generated.h"

class AItemBase;
class UAnimSequenceBase;
class USkinnedAsset;

/**
 *  Anim Instance base for the Horror player pawn's meshes.
 *  Picks a hand hold pose from the ItemTag of the item equipped in each hand,
 *  e.g. Item.Flashlight -> the flashlight hold pose. The pawn pushes equip changes
 *  in through SetHandItem (event driven, nothing is evaluated per frame).
 *  The Anim Blueprint subclass blends RightHandHoldPose over the arm while
 *  bHasRightHandPose is true (and the same for the left hand).
 *
 *  Phone (UHorrorPhoneComponent on the controller): while the phone is out the right arm shows PhoneHoldPose
 *  instead of the item's pose, and the Anim Blueprint puts hand_r on the phone's Grip with a Two Bone IK
 *  (effector PhoneHandLocation, joint target PhoneElbowTarget, both world space) and a hand rotation
 *  (PhoneHandRotation, world space), weighted by PhoneIKAlpha.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorPlayerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:

	/** Hold pose per item tag for an item in the right hand (exact tag match). A two handed item uses this map */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold Poses")
	TMap<FGameplayTag, TObjectPtr<UAnimSequenceBase>> RightHandHoldPoses;

	/** Hold pose per item tag for an item in the left hand (exact tag match) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hold Poses")
	TMap<FGameplayTag, TObjectPtr<UAnimSequenceBase>> LeftHandHoldPoses;

	/** Pose for the right arm, or null when the right hand item has none */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Hold Poses")
	TObjectPtr<UAnimSequenceBase> RightHandHoldPose;

	/** Pose for the left arm, or null when the left hand item has none */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Hold Poses")
	TObjectPtr<UAnimSequenceBase> LeftHandHoldPose;

	/** True while RightHandHoldPose should be blended in */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Hold Poses")
	bool bHasRightHandPose = false;

	/** True while LeftHandHoldPose should be blended in */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Hold Poses")
	bool bHasLeftHandPose = false;

	/**
	 *  Component space rotation that pitches a held item's arm with the view (the body
	 *  itself does not pitch). Added to upperarm_r by the Anim Blueprint. Identity while
	 *  no hold pose is active
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Hold Poses")
	FRotator HoldPoseAimRotation = FRotator::ZeroRotator;

	/** Right arm pose while the phone is in the hand (fingers around it), e.g. the flashlight hold pose. Null = none */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Phone")
	TObjectPtr<UAnimSequenceBase> PhoneHoldPose;

	/** 0..1 weight of the right hand IK onto the phone (follows the raise / lower) */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone")
	float PhoneIKAlpha = 0.0f;

	/** World location for hand_r: the phone's Grip */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone")
	FVector PhoneHandLocation = FVector::ZeroVector;

	/** World rotation for hand_r: fingers / palm as the phone asks (HandFingerDirection / HandPalmDirection) */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone")
	FRotator PhoneHandRotation = FRotator::ZeroRotator;

	/** World location of the elbow target (the phone component's Elbow Target Offset from the camera) */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone")
	FVector PhoneElbowTarget = FVector::ZeroVector;

	/** True while the phone is in the right hand */
	UPROPERTY(Transient, BlueprintReadOnly, Category="Phone")
	bool bPhoneInHand = false;

private:

	/** The right hand item's own pose (RightHandHoldPose shows PhoneHoldPose instead while the phone is out) */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> ItemRightHandPose;

	/** hand_r's own frame: X = towards the middle finger, Z = out of the palm (from the reference pose) */
	FQuat HandBoneFrame = FQuat::Identity;

	/** The mesh HandBoneFrame was read from, and whether it has the finger bones */
	TWeakObjectPtr<const USkinnedAsset> HandFrameAsset;
	bool bHandFrameRead = false;
	bool bHandFrameValid = false;

public:

	/** Updates HoldPoseAimRotation from the pawn's aim while a hold pose is active */
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Updates the hold pose for a hand. Item is null when the hand is cleared. Hand == Any means a two handed item */
	void SetHandItem(EItemEquipHand Hand, const AItemBase* Item);

	/** Clears both hold poses */
	void ClearHandItems();

protected:

	/** Reads the phone (hand IK targets, phone in hand) from the owner's controller */
	void UpdatePhone(const APawn* Pawn);

	/** RightHandHoldPose / bHasRightHandPose from the item's pose or the phone's */
	void ApplyRightHandPose();

	/** Reads HandBoneFrame from the mesh's reference pose (hand_r, middle_01_r, index_01_r, pinky_01_r). False = no such bones */
	bool UpdateHandBoneFrame();

	/** Looks up the pose for Item's tag in Poses. Returns null for no item or no entry */
	static UAnimSequenceBase* FindHoldPose(const TMap<FGameplayTag, TObjectPtr<UAnimSequenceBase>>& Poses, const AItemBase* Item);
};

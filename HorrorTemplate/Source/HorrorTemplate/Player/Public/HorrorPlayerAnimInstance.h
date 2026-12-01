// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "ItemTypes.h"
#include "HorrorPlayerAnimInstance.generated.h"

class AItemBase;
class UAnimSequenceBase;

/**
 *  Anim Instance base for the Horror player pawn's meshes.
 *  Picks a hand hold pose from the ItemTag of the item equipped in each hand,
 *  e.g. Item.Flashlight -> the flashlight hold pose. The pawn pushes equip changes
 *  in through SetHandItem (event driven, nothing is evaluated per frame).
 *  The Anim Blueprint subclass blends RightHandHoldPose over the arm while
 *  bHasRightHandPose is true (and the same for the left hand).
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

public:

	/** Updates HoldPoseAimRotation from the pawn's aim while a hold pose is active */
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Updates the hold pose for a hand. Item is null when the hand is cleared. Hand == Any means a two handed item */
	void SetHandItem(EItemEquipHand Hand, const AItemBase* Item);

	/** Clears both hold poses */
	void ClearHandItems();

protected:

	/** Looks up the pose for Item's tag in Poses. Returns null for no item or no entry */
	static UAnimSequenceBase* FindHoldPose(const TMap<FGameplayTag, TObjectPtr<UAnimSequenceBase>>& Poses, const AItemBase* Item);
};

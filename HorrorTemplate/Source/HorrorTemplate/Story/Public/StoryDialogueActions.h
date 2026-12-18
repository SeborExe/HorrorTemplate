// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Dialogue/DialogueAction.h"
#include "MonologueTypes.h"
#include "Templates/SubclassOf.h"
#include "StoryDialogueActions.generated.h"

class UCameraShakeBase;
class UHorrorPhoneContact;
class UDialogueAsset;

/**
 *  Dialogue option actions that bridge the Dialogue System and the Quest System.
 *  Both plugins stay independent of each other; the game module connects them here.
 *  Add them in a dialogue graph: Option node -> Actions.
 */

/** Grants and / or removes story tags in the player's quest log, e.g. Fact.Talked.Neighbor */
UCLASS(meta = (DisplayName = "Grant Story Tags"))
class HORRORTEMPLATE_API UDialogueAction_GrantStoryTags : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTagContainer TagsToGrant;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTagContainer TagsToRemove;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** Reports a quest event, e.g. Event.Talk.Neighbor, so a "talk to X" objective can complete */
UCLASS(meta = (DisplayName = "Report Quest Event"))
class HORRORTEMPLATE_API UDialogueAction_ReportQuestEvent : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTagContainer ContextTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story", meta = (ClampMin = 1))
	int32 Amount = 1;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** Starts a quest from the quest database, e.g. Quest.Main.TakeOutTrash */
UCLASS(meta = (DisplayName = "Start Quest"))
class HORRORTEMPLATE_API UDialogueAction_StartQuest : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story", meta = (Categories = "Quest"))
	FGameplayTag QuestTag;

	/** Start even if the quest's RequiredTags are not granted yet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	bool bIgnoreRequirements = false;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** The player character says something after this option (a thought after a call). Asset or one line */
UCLASS(meta = (DisplayName = "Play Monologue"))
class HORRORTEMPLATE_API UDialogueAction_PlayMonologue : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monologue")
	FMonologueComment Monologue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monologue")
	EMonologuePlayMode Mode = EMonologuePlayMode::Queue;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** Shakes the camera, e.g. a bang on the other end of a phone call. Goes through UHorrorCameraLibrary */
UCLASS(meta = (DisplayName = "Play Camera Shake"))
class HORRORTEMPLATE_API UDialogueAction_PlayCameraShake : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	TSubclassOf<UCameraShakeBase> Shake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta = (ClampMin = 0))
	float Scale = 1.0f;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A contact starts writing on the phone (UHorrorMessagesComponent), e.g. after a call or from another chat */
UCLASS(meta = (DisplayName = "Start Phone Conversation"))
class HORRORTEMPLATE_API UDialogueAction_StartPhoneConversation : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	TObjectPtr<UHorrorPhoneContact> Contact;

	/** The text conversation (DLG_SMS_*) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	TObjectPtr<UDialogueAsset> Conversation;

	/** A conversation already running with this contact is dropped. Off = it keeps running and this one doesn't start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	bool bReplaceRunning = true;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** Sets the phone's clock (UHorrorPhoneComponent) or moves it on: a time skip after this option, e.g. "Two hours later" */
UCLASS(meta = (DisplayName = "Set Phone Time"))
class HORRORTEMPLATE_API UDialogueAction_SetPhoneTime : public UDialogueAction
{
	GENERATED_BODY()

public:

	/** On: the clock moves on by Advance Minutes. Off: it is set to Hour : Minute */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	bool bAdvance = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone", meta = (EditCondition = "!bAdvance", ClampMin = 0, ClampMax = 23))
	int32 Hour = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone", meta = (EditCondition = "!bAdvance", ClampMin = 0, ClampMax = 59))
	int32 Minute = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone", meta = (EditCondition = "bAdvance"))
	float AdvanceMinutes = 60.0f;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

/** A contact calls the player (UHorrorPhoneCallComponent): the phone rings at once and can be answered when this talk is over. Not from inside a call */
UCLASS(meta = (DisplayName = "Start Phone Call"))
class HORRORTEMPLATE_API UDialogueAction_StartPhoneCall : public UDialogueAction
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	TObjectPtr<UHorrorPhoneContact> Contact;

	/** The spoken call (DLG_Call_*) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	TObjectPtr<UDialogueAsset> Conversation;

	/** Seconds it rings before it counts as missed. 0 = until answered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone", meta = (ClampMin = 0, Units = "s"))
	float RingTime = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Phone")
	bool bCanDecline = true;

	virtual FText GetDescription_Implementation() const override;

protected:

	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) override;
};

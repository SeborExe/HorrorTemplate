// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorPhoneCallTypes.generated.h"

class UHorrorPhoneContact;
class UTexture2D;

/** How an incoming call ended */
UENUM(BlueprintType)
enum class EHorrorCallResult : uint8
{
	/** Picked up and talked */
	Answered,
	/** Rang out */
	Missed,
	/** The player declined it */
	Declined
};

/** What the phone's call system is doing */
UENUM(BlueprintType)
enum class EHorrorCallState : uint8
{
	Idle,
	/** Ringing, waiting for the player */
	Ringing,
	/** Answered, the phone goes to the ear */
	Connecting,
	/** The call's dialogue runs */
	InCall
};

/** One call in the call log. Saved */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneCallRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TSoftObjectPtr<UHorrorPhoneContact> Contact;

	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Call")
	EHorrorCallResult Result = EHorrorCallResult::Missed;

	/** The phone's clock when it rang, e.g. 23:52 */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Call")
	FText Time;

	/** A missed call the player has not looked at yet (the Phone app's badge) */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Call")
	bool bNew = false;
};

/** What the Phone app shows for one caller / call */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoneCallView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Call")
	TObjectPtr<UHorrorPhoneContact> Contact = nullptr;

	UPROPERTY(BlueprintReadOnly, Category="Call")
	FText DisplayName;

	/** Null = no picture (draw the first letter) */
	UPROPERTY(BlueprintReadOnly, Category="Call")
	TObjectPtr<UTexture2D> Avatar = nullptr;

	UPROPERTY(BlueprintReadOnly, Category="Call")
	EHorrorCallResult Result = EHorrorCallResult::Missed;

	UPROPERTY(BlueprintReadOnly, Category="Call")
	FText Time;

	/** A missed call not looked at yet (red) */
	UPROPERTY(BlueprintReadOnly, Category="Call")
	bool bNew = false;
};

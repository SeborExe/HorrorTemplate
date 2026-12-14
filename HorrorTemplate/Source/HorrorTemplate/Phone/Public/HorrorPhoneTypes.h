// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HorrorPhoneTypes.generated.h"

/**
 *  What the player does with the phone (UHorrorPhoneComponent)
 */
UENUM(BlueprintType)
enum class EHorrorPhoneMode : uint8
{
	/** In the pocket, hidden */
	Stowed	UMETA(DisplayName = "Stowed"),

	/** Held up in front of the face, the screen UI takes the input (look locked, slow walk) */
	Using	UMETA(DisplayName = "Using"),

	/** Held low in the right hand as a flashlight, normal controls */
	Torch	UMETA(DisplayName = "Torch"),

	/** At the ear during a phone call (UHorrorPhoneCallComponent): the dialogue has the input, no phone UI */
	Call	UMETA(DisplayName = "Call")
};

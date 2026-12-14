// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HorrorPhotoTypes.generated.h"

/** What the phone camera does on the shutter */
UENUM(BlueprintType)
enum class EHorrorCameraMode : uint8
{
	/** A plain photo */
	Photo,
	/** A photo with the LED flash (lights the shot; the stalker may notice the flash) */
	Flash,
	/** Night vision: brighter, green, drains the battery while the camera is up */
	Night
};

/** One photo in the gallery. Saved */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorPhoto
{
	GENERATED_BODY()

	/** The picture, JPEG */
	UPROPERTY(SaveGame)
	TArray<uint8> ImageData;

	/** The phone's clock when it was taken */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Photo")
	FText Time;

	/** Photo Tags of the photo targets in the shot */
	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Photo")
	FGameplayTagContainer Subjects;

	UPROPERTY(BlueprintReadOnly, SaveGame, Category="Photo")
	EHorrorCameraMode Mode = EHorrorCameraMode::Photo;
};

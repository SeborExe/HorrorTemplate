// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "HorrorCameraShakes.generated.h"

/**
 *  Ready-made camera shakes. Each one uses a Perlin noise pattern (EngineCameras plugin) as
 *  its root pattern, tuned in the constructor. To adjust one, make a Blueprint subclass and
 *  edit Root Shake Pattern in its Class Defaults - or create your own from scratch:
 *  Blueprint Class -> CameraShakeBase, Root Shake Pattern = Perlin Noise / Wave Oscillator.
 *
 *  Play any of them with UHorrorCameraLibrary::PlayCameraShake ("Play Camera Shake" node).
 *  Rotation amplitudes are in degrees, location amplitudes in cm, frequencies in Hz.
 */

/** Base for the presets: swaps the root pattern for a Perlin noise one, like UDefaultCameraShakeBase */
UCLASS(Abstract, Blueprintable)
class HORRORTEMPLATE_API UHorrorCameraShakeBase : public UCameraShakeBase
{
	GENERATED_BODY()

public:

	UHorrorCameraShakeBase(const FObjectInitializer& ObjectInitializer);
};

/** Short, hard hit: a door slamming, something falling, a jumpscare. ~0.4 s */
UCLASS(meta = (DisplayName = "Horror Shake: Impact"))
class HORRORTEMPLATE_API UHorrorShake_Impact : public UHorrorCameraShakeBase
{
	GENERATED_BODY()

public:

	UHorrorShake_Impact(const FObjectInitializer& ObjectInitializer);
};

/** Heavy, slow rumble: a train passing, a distant blast, the house shaking. ~2.5 s */
UCLASS(meta = (DisplayName = "Horror Shake: Rumble"))
class HORRORTEMPLATE_API UHorrorShake_Rumble : public UHorrorCameraShakeBase
{
	GENERATED_BODY()

public:

	UHorrorShake_Rumble(const FObjectInitializer& ObjectInitializer);
};

/**
 *  Barely visible, continuous tremble while the player is scared. Runs until stopped:
 *  keep the instance returned by Play Camera Shake and pass it to Stop Camera Shake
 *  (or use Stop Camera Shakes Of Class). Only one plays at a time
 */
UCLASS(meta = (DisplayName = "Horror Shake: Fear (looping)"))
class HORRORTEMPLATE_API UHorrorShake_Fear : public UHorrorCameraShakeBase
{
	GENERATED_BODY()

public:

	UHorrorShake_Fear(const FObjectInitializer& ObjectInitializer);
};

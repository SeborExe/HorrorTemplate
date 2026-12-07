// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorCameraShakes.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

/*
 *  Tuning notes
 *  - Perlin noise returns roughly -1..1, mostly within +-0.6, so the peak you see is a bit
 *    under Amplitude. Rotation is in degrees, location in cm, frequency in noise cycles/s.
 *  - The noise is 0 at whole-number offsets and the pattern starts at one, so a shake always
 *    starts from rest - no blend-in needed for a hard hit.
 *  - UPerlinNoiseCameraShakePattern's constructor sets RotationAmplitudeMultiplier to 0
 *    (location-only by default). Every preset must set it back, or rotation does nothing.
 *  - Rotation sells a shake in first person; location barely reads, FOV reads as a zoom.
 */

namespace HorrorCameraShakesPrivate
{
	/** The Perlin pattern every preset was given by UHorrorCameraShakeBase */
	static UPerlinNoiseCameraShakePattern* GetPerlin(const UCameraShakeBase* Shake)
	{
		UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(Shake->GetRootShakePattern());
		ensureMsgf(Pattern, TEXT("%s has no Perlin noise root pattern"), *GetNameSafe(Shake));
		return Pattern;
	}

	static void SetShaker(FPerlinNoiseShaker& Shaker, float Amplitude, float Frequency)
	{
		Shaker.Amplitude = Amplitude;
		Shaker.Frequency = Frequency;
	}

	/** Rotation + location on, FOV off - the base every preset starts from */
	static void ResetPattern(UPerlinNoiseCameraShakePattern* Pattern)
	{
		Pattern->RotationAmplitudeMultiplier = 1.0f;
		Pattern->RotationFrequencyMultiplier = 1.0f;
		Pattern->LocationAmplitudeMultiplier = 1.0f;
		Pattern->LocationFrequencyMultiplier = 1.0f;

		SetShaker(Pattern->X, 0.0f, 0.0f);
		SetShaker(Pattern->Y, 0.0f, 0.0f);
		SetShaker(Pattern->Z, 0.0f, 0.0f);
		SetShaker(Pattern->FOV, 0.0f, 0.0f);
	}
}

UHorrorCameraShakeBase::UHorrorCameraShakeBase(const FObjectInitializer& ObjectInitializer)
	// same as the engine's UDefaultCameraShakeBase: the base creates "RootShakePattern", we pick its class
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UPerlinNoiseCameraShakePattern>(TEXT("RootShakePattern")))
{
	// subclasses made in Blueprint start with rotation enabled too
	if (UPerlinNoiseCameraShakePattern* Pattern = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern()))
	{
		Pattern->RotationAmplitudeMultiplier = 1.0f;
	}
}

UHorrorShake_Impact::UHorrorShake_Impact(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace HorrorCameraShakesPrivate;

	if (UPerlinNoiseCameraShakePattern* Pattern = GetPerlin(this))
	{
		ResetPattern(Pattern);

		// hits at once, then dies away
		Pattern->Duration = 0.55f;
		Pattern->BlendInTime = 0.0f;
		Pattern->BlendOutTime = 0.45f;

		// a hard jolt: the head snaps up/down and tilts
		SetShaker(Pattern->Pitch, 6.0f, 11.0f);
		SetShaker(Pattern->Yaw, 3.0f, 9.0f);
		SetShaker(Pattern->Roll, 5.0f, 8.0f);

		SetShaker(Pattern->Y, 2.0f, 12.0f);
		SetShaker(Pattern->Z, 3.0f, 14.0f);
	}
}

UHorrorShake_Rumble::UHorrorShake_Rumble(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace HorrorCameraShakesPrivate;

	// a second rumble restarts the first instead of doubling it
	bSingleInstance = true;

	if (UPerlinNoiseCameraShakePattern* Pattern = GetPerlin(this))
	{
		ResetPattern(Pattern);

		Pattern->Duration = 3.0f;
		Pattern->BlendInTime = 0.3f;
		Pattern->BlendOutTime = 1.0f;

		// fast, constant vibration - the floor shakes under you
		SetShaker(Pattern->Pitch, 1.2f, 16.0f);
		SetShaker(Pattern->Yaw, 0.8f, 14.0f);
		SetShaker(Pattern->Roll, 1.5f, 11.0f);

		SetShaker(Pattern->X, 0.8f, 18.0f);
		SetShaker(Pattern->Y, 1.5f, 17.0f);
		SetShaker(Pattern->Z, 2.5f, 20.0f);
	}
}

UHorrorShake_Fear::UHorrorShake_Fear(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace HorrorCameraShakesPrivate;

	bSingleInstance = true;

	if (UPerlinNoiseCameraShakePattern* Pattern = GetPerlin(this))
	{
		ResetPattern(Pattern);

		// zero or less = runs until stopped
		Pattern->Duration = 0.0f;
		Pattern->BlendInTime = 1.5f;
		Pattern->BlendOutTime = 2.0f;

		// uneasy handheld sway: slow, wide, mostly tilt
		SetShaker(Pattern->Pitch, 1.5f, 0.9f);
		SetShaker(Pattern->Yaw, 1.5f, 0.7f);
		SetShaker(Pattern->Roll, 2.5f, 0.5f);

		SetShaker(Pattern->Z, 1.0f, 1.2f);
	}
}

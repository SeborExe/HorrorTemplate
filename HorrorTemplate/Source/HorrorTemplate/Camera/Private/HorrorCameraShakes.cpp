// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorCameraShakes.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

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
}

UHorrorCameraShakeBase::UHorrorCameraShakeBase(const FObjectInitializer& ObjectInitializer)
	// same as the engine's UDefaultCameraShakeBase: the base creates "RootShakePattern", we pick its class
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UPerlinNoiseCameraShakePattern>(TEXT("RootShakePattern")))
{
}

UHorrorShake_Impact::UHorrorShake_Impact(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace HorrorCameraShakesPrivate;

	if (UPerlinNoiseCameraShakePattern* Pattern = GetPerlin(this))
	{
		Pattern->Duration = 0.4f;
		Pattern->BlendInTime = 0.02f;
		Pattern->BlendOutTime = 0.3f;

		// fast, mostly rotational jolt
		SetShaker(Pattern->Pitch, 2.5f, 22.0f);
		SetShaker(Pattern->Yaw, 1.5f, 20.0f);
		SetShaker(Pattern->Roll, 1.5f, 18.0f);

		SetShaker(Pattern->X, 0.0f, 0.0f);
		SetShaker(Pattern->Y, 1.0f, 20.0f);
		SetShaker(Pattern->Z, 1.5f, 22.0f);

		SetShaker(Pattern->FOV, 1.0f, 10.0f);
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
		Pattern->Duration = 2.5f;
		Pattern->BlendInTime = 0.4f;
		Pattern->BlendOutTime = 0.8f;

		// slow and heavy, more movement than rotation
		SetShaker(Pattern->Pitch, 0.8f, 6.0f);
		SetShaker(Pattern->Yaw, 0.6f, 5.0f);
		SetShaker(Pattern->Roll, 0.6f, 4.0f);

		SetShaker(Pattern->X, 1.0f, 8.0f);
		SetShaker(Pattern->Y, 1.0f, 8.0f);
		SetShaker(Pattern->Z, 1.5f, 10.0f);

		SetShaker(Pattern->FOV, 0.0f, 0.0f);
	}
}

UHorrorShake_Fear::UHorrorShake_Fear(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	using namespace HorrorCameraShakesPrivate;

	bSingleInstance = true;

	if (UPerlinNoiseCameraShakePattern* Pattern = GetPerlin(this))
	{
		// zero or less = runs until stopped
		Pattern->Duration = 0.0f;
		Pattern->BlendInTime = 1.0f;
		Pattern->BlendOutTime = 1.5f;

		// slow drift, felt more than seen
		SetShaker(Pattern->Pitch, 0.3f, 1.5f);
		SetShaker(Pattern->Yaw, 0.25f, 1.2f);
		SetShaker(Pattern->Roll, 0.4f, 0.8f);

		SetShaker(Pattern->X, 0.0f, 0.0f);
		SetShaker(Pattern->Y, 0.0f, 0.0f);
		SetShaker(Pattern->Z, 0.2f, 1.0f);

		SetShaker(Pattern->FOV, 0.0f, 0.0f);
	}
}

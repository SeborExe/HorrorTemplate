// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorCameraLibrary.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "ForcedLookComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorTemplate.h"

namespace HorrorCameraPrivate
{
	/** Global shake multiplier. One value per process - fine for a single player game */
	static float ShakeIntensity = 1.0f;

	static APlayerCameraManager* GetCameraManager(const UObject* WorldContextObject, int32 PlayerIndex)
	{
		return UGameplayStatics::GetPlayerCameraManager(WorldContextObject, PlayerIndex);
	}

	/** 1 inside InnerRadius, 0 beyond OuterRadius, (1 - t)^Falloff in between */
	static float RadialScale(float Distance, float InnerRadius, float OuterRadius, float Falloff)
	{
		if (Distance <= InnerRadius)
		{
			return 1.0f;
		}

		if (Distance >= OuterRadius || OuterRadius <= InnerRadius)
		{
			return 0.0f;
		}

		const float Alpha = (Distance - InnerRadius) / (OuterRadius - InnerRadius);
		return FMath::Pow(1.0f - Alpha, FMath::Max(Falloff, KINDA_SMALL_NUMBER));
	}
}

UCameraShakeBase* UHorrorCameraLibrary::PlayCameraShake(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, float Scale, int32 PlayerIndex)
{
	using namespace HorrorCameraPrivate;

	const float FinalScale = Scale * ShakeIntensity;

	if (!Shake || FinalScale <= 0.0f)
	{
		return nullptr;
	}

	APlayerCameraManager* CameraManager = GetCameraManager(WorldContextObject, PlayerIndex);
	if (!CameraManager)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("PlayCameraShake: no camera manager for player %d."), PlayerIndex);
		return nullptr;
	}

	return CameraManager->StartCameraShake(Shake, FinalScale);
}

UCameraShakeBase* UHorrorCameraLibrary::PlayCameraShakeAtLocation(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, FVector Epicenter, float InnerRadius, float OuterRadius, float Scale, float Falloff, int32 PlayerIndex)
{
	using namespace HorrorCameraPrivate;

	const APlayerCameraManager* CameraManager = GetCameraManager(WorldContextObject, PlayerIndex);
	if (!CameraManager)
	{
		return nullptr;
	}

	const float Distance = static_cast<float>(FVector::Dist(CameraManager->GetCameraLocation(), Epicenter));
	const float DistanceScale = RadialScale(Distance, InnerRadius, OuterRadius, Falloff);

	return PlayCameraShake(WorldContextObject, Shake, Scale * DistanceScale, PlayerIndex);
}

void UHorrorCameraLibrary::StopCameraShake(const UObject* WorldContextObject, UCameraShakeBase* ShakeInstance, bool bImmediately, int32 PlayerIndex)
{
	if (!ShakeInstance)
	{
		return;
	}

	if (APlayerCameraManager* CameraManager = HorrorCameraPrivate::GetCameraManager(WorldContextObject, PlayerIndex))
	{
		CameraManager->StopCameraShake(ShakeInstance, bImmediately);
	}
}

void UHorrorCameraLibrary::StopCameraShakesOfClass(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, bool bImmediately, int32 PlayerIndex)
{
	if (!Shake)
	{
		return;
	}

	if (APlayerCameraManager* CameraManager = HorrorCameraPrivate::GetCameraManager(WorldContextObject, PlayerIndex))
	{
		CameraManager->StopAllInstancesOfCameraShake(Shake, bImmediately);
	}
}

void UHorrorCameraLibrary::StopAllCameraShakes(const UObject* WorldContextObject, bool bImmediately, int32 PlayerIndex)
{
	if (APlayerCameraManager* CameraManager = HorrorCameraPrivate::GetCameraManager(WorldContextObject, PlayerIndex))
	{
		CameraManager->StopAllCameraShakes(bImmediately);
	}
}

void UHorrorCameraLibrary::SetCameraShakeIntensity(float NewIntensity)
{
	HorrorCameraPrivate::ShakeIntensity = FMath::Clamp(NewIntensity, 0.0f, 2.0f);
}

float UHorrorCameraLibrary::GetCameraShakeIntensity()
{
	return HorrorCameraPrivate::ShakeIntensity;
}

UForcedLookComponent* UHorrorCameraLibrary::GetForcedLook(const UObject* WorldContextObject, int32 PlayerIndex, bool bCreateIfMissing)
{
	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex);
	if (!PlayerController)
	{
		return nullptr;
	}

	UForcedLookComponent* ForcedLook = PlayerController->FindComponentByClass<UForcedLookComponent>();

	// AHorrorMainPlayerController has one; any other controller gets one on first use
	if (!ForcedLook && bCreateIfMissing)
	{
		ForcedLook = NewObject<UForcedLookComponent>(PlayerController, TEXT("ForcedLook"));
		ForcedLook->RegisterComponent();
	}

	return ForcedLook;
}

UForcedLookComponent* UHorrorCameraLibrary::ForceLookAtLocation(const UObject* WorldContextObject, FVector Location, float TurnTime, float HoldTime, bool bLockMovement, int32 PlayerIndex)
{
	UForcedLookComponent* ForcedLook = GetForcedLook(WorldContextObject, PlayerIndex, true);
	if (ForcedLook)
	{
		ForcedLook->LookAtLocation(Location, TurnTime, HoldTime, bLockMovement);
	}

	return ForcedLook;
}

UForcedLookComponent* UHorrorCameraLibrary::ForceLookAtComponent(const UObject* WorldContextObject, USceneComponent* Target, FName SocketName, float TurnTime, float HoldTime, bool bLockMovement, int32 PlayerIndex)
{
	if (!Target)
	{
		return nullptr;
	}

	UForcedLookComponent* ForcedLook = GetForcedLook(WorldContextObject, PlayerIndex, true);
	if (ForcedLook)
	{
		ForcedLook->LookAtComponent(Target, SocketName, TurnTime, HoldTime, bLockMovement);
	}

	return ForcedLook;
}

void UHorrorCameraLibrary::StopForcedLook(const UObject* WorldContextObject, int32 PlayerIndex)
{
	if (UForcedLookComponent* ForcedLook = GetForcedLook(WorldContextObject, PlayerIndex, false))
	{
		ForcedLook->StopForcedLook();
	}
}

bool UHorrorCameraLibrary::IsForcedLookActive(const UObject* WorldContextObject, int32 PlayerIndex)
{
	const UForcedLookComponent* ForcedLook = GetForcedLook(WorldContextObject, PlayerIndex, false);
	return ForcedLook && ForcedLook->IsForcedLookActive();
}

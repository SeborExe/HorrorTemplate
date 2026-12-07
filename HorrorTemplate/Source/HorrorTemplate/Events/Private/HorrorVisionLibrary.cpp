// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorVisionLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace HorrorVisionPrivate
{
	/** Visible in game, ignoring the owner actor's hidden flag (a hidden jumpscare still has its meshes "visible") */
	static bool IsPrimitiveShown(const UPrimitiveComponent* Primitive)
	{
		return Primitive && Primitive->IsRegistered() && Primitive->IsVisible() && !Primitive->bHiddenInGame;
	}
}

EWatchState UHorrorVisionLibrary::GetActorWatchState(const UObject* WorldContextObject, AActor* Actor, float LookAngle, float MaxDistance, bool bRequireRendered, int32 PlayerIndex)
{
	if (!Actor || (bRequireRendered && !WasActorRendered(Actor)))
	{
		return EWatchState::NotVisible;
	}

	TArray<FVector> Points;
	GatherActorWatchPoints(Actor, Points);

	return EvaluatePoints(UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex), Points, LookAngle, MaxDistance, Actor);
}

EWatchState UHorrorVisionLibrary::GetLocationWatchState(const UObject* WorldContextObject, FVector Location, float LookAngle, float MaxDistance, AActor* IgnoreActor, int32 PlayerIndex)
{
	const FVector Points[] = { Location };
	return EvaluatePoints(UGameplayStatics::GetPlayerController(WorldContextObject, PlayerIndex), Points, LookAngle, MaxDistance, IgnoreActor);
}

void UHorrorVisionLibrary::GatherActorWatchPoints(const AActor* Actor, TArray<FVector>& OutPoints)
{
	OutPoints.Reset();

	if (!Actor)
	{
		return;
	}

	// union of the meshes the player could see; trigger boxes and other hidden shapes are skipped
	FBox Box(ForceInit);
	TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
	for (const UPrimitiveComponent* Primitive : Primitives)
	{
		if (HorrorVisionPrivate::IsPrimitiveShown(Primitive))
		{
			Box += Primitive->Bounds.GetBox();
		}
	}

	if (!Box.IsValid)
	{
		OutPoints.Add(Actor->GetActorLocation());
		return;
	}

	const FVector Center = Box.GetCenter();
	const FVector Up(0.0, 0.0, Box.GetExtent().Z * 0.6);

	OutPoints.Add(Center);
	OutPoints.Add(Center + Up);
	OutPoints.Add(Center - Up);
}

bool UHorrorVisionLibrary::WasActorRendered(const AActor* Actor)
{
	if (!Actor)
	{
		return false;
	}

	TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
	for (const UPrimitiveComponent* Primitive : Primitives)
	{
		if (HorrorVisionPrivate::IsPrimitiveShown(Primitive) && Primitive->WasRecentlyRendered(0.2f))
		{
			return true;
		}
	}

	return false;
}

EWatchState UHorrorVisionLibrary::EvaluatePoints(const APlayerController* PlayerController, TConstArrayView<FVector> Points, float LookAngle, float MaxDistance, const AActor* IgnoreActor)
{
	const APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	const UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;
	if (!CameraManager || !World || Points.Num() == 0)
	{
		return EWatchState::NotVisible;
	}

	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController->GetViewportSize(ViewportX, ViewportY);
	if (ViewportX <= 0 || ViewportY <= 0)
	{
		return EWatchState::NotVisible;
	}

	const FVector CameraLocation = CameraManager->GetCameraLocation();
	const FVector CameraForward = CameraManager->GetCameraRotation().Vector();
	const float CosLookAngle = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(LookAngle, 0.0f, 89.0f)));

	// the player, what they hold / inspect, and the tested actor never block the view
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorWatchVisibility), false);
	Params.AddIgnoredActor(IgnoreActor);
	if (APawn* Pawn = PlayerController->GetPawn())
	{
		Params.AddIgnoredActor(Pawn);

		TArray<AActor*> Attached;
		Pawn->GetAttachedActors(Attached, true, true);
		Params.AddIgnoredActors(Attached);
	}

	EWatchState Best = EWatchState::NotVisible;

	for (const FVector& Point : Points)
	{
		const FVector ToPoint = Point - CameraLocation;
		const float Distance = static_cast<float>(ToPoint.Size());

		if (MaxDistance > 0.0f && Distance > MaxDistance)
		{
			continue;
		}

		// in front of the camera and inside the viewport
		FVector2D Screen;
		if (!PlayerController->ProjectWorldLocationToScreen(Point, Screen, true)
			|| Screen.X < 0.0 || Screen.Y < 0.0 || Screen.X > ViewportX || Screen.Y > ViewportY)
		{
			continue;
		}

		// anything blocking Visibility between the eyes and the point hides it
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, CameraLocation, Point, ECC_Visibility, Params))
		{
			continue;
		}

		const bool bInLookCone = Distance < KINDA_SMALL_NUMBER
			|| FVector::DotProduct(ToPoint / Distance, CameraForward) >= CosLookAngle;

		if (bInLookCone)
		{
			return EWatchState::LookedAt;
		}

		Best = EWatchState::Peripheral;
	}

	return Best;
}

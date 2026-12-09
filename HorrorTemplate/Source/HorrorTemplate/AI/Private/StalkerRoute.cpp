// Copyright Epic Games, Inc. All Rights Reserved.

#include "StalkerRoute.h"
#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

AStalkerRoute::AStalkerRoute()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(Root);
	}
#endif

	// a route is level data only
	SetHidden(true);
	SetCanBeDamaged(false);
}

FVector AStalkerRoute::GetPointLocation(int32 Index) const
{
	return Waypoints.IsValidIndex(Index) ? GetActorTransform().TransformPosition(Waypoints[Index].Location) : GetActorLocation();
}

int32 AStalkerRoute::FindNearestPoint(FVector Location) const
{
	int32 Best = INDEX_NONE;
	float BestDistance = TNumericLimits<float>::Max();

	for (int32 Index = 0; Index < Waypoints.Num(); ++Index)
	{
		const float Distance = FVector::DistSquared(GetPointLocation(Index), Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Index;
		}
	}

	return Best;
}

int32 AStalkerRoute::GetNextPoint(int32 Index, int32& Direction) const
{
	const int32 Num = Waypoints.Num();
	if (Num == 0)
	{
		return INDEX_NONE;
	}
	if (Num == 1)
	{
		return Mode == EStalkerRouteMode::Once ? INDEX_NONE : 0;
	}

	Direction = Direction >= 0 ? 1 : -1;
	const int32 Next = Index + Direction;

	if (Next >= 0 && Next < Num)
	{
		return Next;
	}

	switch (Mode)
	{
	case EStalkerRouteMode::Loop:
		return Direction > 0 ? 0 : Num - 1;

	case EStalkerRouteMode::PingPong:
		Direction = -Direction;
		return Index + Direction;

	default:
		return INDEX_NONE;
	}
}

void AStalkerRoute::DrawRoute(float Duration) const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (int32 Index = 0; Index < Waypoints.Num(); ++Index)
	{
		const FVector Point = GetPointLocation(Index);
		DrawDebugSphere(World, Point, 15.0f, 8, FColor::Orange, false, Duration);
		DrawDebugString(World, Point + FVector(0.0f, 0.0f, 30.0f), FString::Printf(TEXT("%d"), Index), nullptr, FColor::Orange, Duration);

		if (Index > 0)
		{
			DrawDebugLine(World, GetPointLocation(Index - 1), Point, FColor::Orange, false, Duration);
		}
	}

	if (Mode == EStalkerRouteMode::Loop && Waypoints.Num() > 2)
	{
		DrawDebugLine(World, GetPointLocation(Waypoints.Num() - 1), GetPointLocation(0), FColor::Orange, false, Duration);
	}
#endif
}

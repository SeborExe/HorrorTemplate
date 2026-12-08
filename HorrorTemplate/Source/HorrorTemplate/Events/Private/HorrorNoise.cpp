// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorNoise.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Perception/AISense_Hearing.h"

namespace HorrorNoisePrivate
{
	static TAutoConsoleVariable<int32> CVarNoiseDebug(
		TEXT("Horror.Noise.Debug"), 0,
		TEXT("1 = draw a sphere for every gameplay noise (radius = loudness x Horror.Noise.DebugRange)"));

	static TAutoConsoleVariable<float> CVarNoiseDebugRange(
		TEXT("Horror.Noise.DebugRange"), 1500.0f,
		TEXT("Hearing range (cm) used to size the noise debug spheres - match the AI's Hearing Range"));
}

void UHorrorNoiseSubsystem::MakeNoise(const FVector& Location, float Loudness, AActor* Instigator, FName Tag)
{
	Loudness = FMath::Clamp(Loudness, 0.0f, 1.0f);
	if (Loudness <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UAISense_Hearing::ReportNoiseEvent(World, Location, Loudness, Instigator, 0.0f, Tag);

#if ENABLE_DRAW_DEBUG
	if (HorrorNoisePrivate::CVarNoiseDebug.GetValueOnGameThread() > 0)
	{
		const float Radius = Loudness * HorrorNoisePrivate::CVarNoiseDebugRange.GetValueOnGameThread();
		const FColor Color = FColor::MakeRedToGreenColorFromScalar(1.0f - Loudness);
		DrawDebugSphere(World, Location, Radius, 16, Color, false, 1.5f);
		DrawDebugString(World, Location + FVector(0.0f, 0.0f, 20.0f), FString::Printf(TEXT("%s %.2f"), *Tag.ToString(), Loudness), nullptr, Color, 1.5f);
	}
#endif

	OnNoise.Broadcast(Location, Loudness, Instigator, Tag);
}

void UHorrorNoiseLibrary::ReportNoise(const UObject* WorldContextObject, FVector Location, float Loudness, AActor* Instigator, FName Tag)
{
	if (UHorrorNoiseSubsystem* Noise = GetNoiseSubsystem(WorldContextObject))
	{
		Noise->MakeNoise(Location, Loudness, Instigator, Tag);
	}
}

UHorrorNoiseSubsystem* UHorrorNoiseLibrary::GetNoiseSubsystem(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UHorrorNoiseSubsystem>() : nullptr;
}

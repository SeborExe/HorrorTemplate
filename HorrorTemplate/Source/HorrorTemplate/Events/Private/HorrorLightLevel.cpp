// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorLightLevel.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "LightItem.h"

namespace HorrorLightPrivate
{
	static TAutoConsoleVariable<int32> CVarDebug(
		TEXT("Horror.Light.Debug"), 0,
		TEXT("1 = draw a line from every light that reaches the player (brighter = more light)"));

	/** Lights are re-collected this often (lights spawned / destroyed meanwhile) */
	constexpr double LightsRefreshInterval = 1.0;

	/** The player's level is cached this long */
	constexpr double PlayerCacheTime = 0.1;

	/** Directional lights are traced this far towards the sky */
	constexpr float SkyTraceDistance = 50000.0f;

	/** Actor plus everything attached to it (held items) */
	static void GatherIgnored(const AActor* Actor, TArray<const AActor*>& OutIgnored)
	{
		if (!Actor)
		{
			return;
		}

		OutIgnored.Add(Actor);
		TArray<AActor*> Attached;
		Actor->GetAttachedActors(Attached, true, true);
		for (const AActor* Child : Attached)
		{
			OutIgnored.Add(Child);
		}
	}
}

// ---------------------------------------------------------------- subsystem

void UHorrorLightSubsystem::RefreshLights() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - LightsRefreshTime < HorrorLightPrivate::LightsRefreshInterval && LightsRefreshTime >= 0.0)
	{
		return;
	}

	LightsRefreshTime = Now;
	Lights.Reset();

	for (TObjectIterator<ULightComponent> It; It; ++It)
	{
		ULightComponent* Light = *It;
		if (Light && Light->GetWorld() == World && Light->IsRegistered() && !Light->IsTemplate())
		{
			Lights.Add(Light);
		}
	}
}

float UHorrorLightSubsystem::GetLux(const ULightComponent* Light, const FVector& Location, const TArray<const AActor*>& IgnoredActors) const
{
	const UWorld* World = GetWorld();
	if (!World || !Light || !Light->bAffectsWorld || !Light->IsVisible() || Light->Intensity <= 0.0f)
	{
		return 0.0f;
	}

	const AActor* LightOwner = Light->GetOwner();
	if (LightOwner && (LightOwner->IsHidden() || IgnoredActors.Contains(LightOwner)))
	{
		return 0.0f;
	}

	const float ColorScale = Light->GetLightColor().GetLuminance();
	if (ColorScale <= 0.0f)
	{
		return 0.0f;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorLightLevel), false);
	for (const AActor* Ignored : IgnoredActors)
	{
		Params.AddIgnoredActor(Ignored);
	}
	if (LightOwner)
	{
		// the lamp's own shade / bulb mesh
		Params.AddIgnoredActor(LightOwner);
	}

	// the sun / moon: lux, if the sky is visible from here
	if (const UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(Light))
	{
		const FVector ToSky = -Sun->GetDirection();
		if (World->LineTraceTestByChannel(Location, Location + ToSky * HorrorLightPrivate::SkyTraceDistance, ECC_Visibility, Params))
		{
			return 0.0f;
		}
		return Sun->Intensity * ColorScale;
	}

	const ULocalLightComponent* Local = Cast<ULocalLightComponent>(Light);
	if (!Local)
	{
		// sky lights and others: covered by the ambient level
		return 0.0f;
	}

	const FVector LightLocation = Local->GetComponentLocation();
	const float Distance = FVector::Dist(LightLocation, Location);
	const float Radius = Local->AttenuationRadius;
	if (Radius <= 0.0f || Distance >= Radius)
	{
		return 0.0f;
	}

	// the spot cone (soft between the inner and the outer angle)
	float ConeScale = 1.0f;
	float CosHalfCone = -1.0f;
	if (const USpotLightComponent* Spot = Cast<USpotLightComponent>(Local))
	{
		const float Outer = FMath::Clamp(Spot->OuterConeAngle, 1.0f, 89.0f);
		const float Inner = FMath::Clamp(Spot->InnerConeAngle, 0.0f, Outer);
		const float CosOuter = FMath::Cos(FMath::DegreesToRadians(Outer));
		const float CosInner = FMath::Cos(FMath::DegreesToRadians(Inner));
		const float CosAngle = FVector::DotProduct(Spot->GetDirection(), (Location - LightLocation).GetSafeNormal());
		if (CosAngle <= CosOuter)
		{
			return 0.0f;
		}
		ConeScale = CosInner > CosOuter ? FMath::SmoothStep(CosOuter, CosInner, CosAngle) : 1.0f;
		CosHalfCone = CosOuter;
	}

	// shadow
	if (World->LineTraceTestByChannel(LightLocation, Location, ECC_Visibility, Params))
	{
		return 0.0f;
	}

	// intensity in candelas (Nits can't be converted without the source size: taken as is)
	const ELightUnits Units = Local->IntensityUnits;
	const float ToCandelas = Units == ELightUnits::Nits ? 1.0f : ULocalLightComponent::GetUnitsConversionFactor(Units, ELightUnits::Candelas, CosHalfCone);
	const float Candelas = Local->Intensity * ToCandelas;

	// inverse square (metres, not closer than 25 cm) with UE's window at the attenuation radius
	const float Metres = FMath::Max(Distance / 100.0f, 0.25f);
	const float Window = FMath::Square(FMath::Clamp(1.0f - FMath::Pow(Distance / Radius, 4.0f), 0.0f, 1.0f));

	return Candelas / (Metres * Metres) * Window * ConeScale * ColorScale;
}

float UHorrorLightSubsystem::GetLightLevelAt(const FVector& Location, const AActor* IgnoreActor) const
{
	RefreshLights();

	TArray<const AActor*> IgnoredActors;
	HorrorLightPrivate::GatherIgnored(IgnoreActor, IgnoredActors);

	float Lux = 0.0f;
	for (const TWeakObjectPtr<ULightComponent>& Light : Lights)
	{
		Lux += GetLux(Light.Get(), Location, IgnoredActors);
	}

	// sqrt: dim light already shows a silhouette
	const float FromLights = FullyLitLux > 0.0f ? FMath::Sqrt(FMath::Max(Lux, 0.0f) / FullyLitLux) : 0.0f;
	return FMath::Clamp(AmbientLightLevel + FromLights, 0.0f, 1.0f);
}

float UHorrorLightSubsystem::GetPlayerLightLevel()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 1.0f;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - CachedPlayerTime < HorrorLightPrivate::PlayerCacheTime)
	{
		return CachedPlayerLevel;
	}
	CachedPlayerTime = Now;

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		CachedPlayerLevel = 1.0f;
		return CachedPlayerLevel;
	}

	// the better lit of chest and head (a lamp over a table may light only the face)
	CachedPlayerLevel = FMath::Max(GetLightLevelAt(Player->GetActorLocation(), Player), GetLightLevelAt(Player->GetPawnViewLocation(), Player));

#if ENABLE_DRAW_DEBUG
	if (HorrorLightPrivate::CVarDebug.GetValueOnGameThread() > 0)
	{
		TArray<const AActor*> IgnoredActors;
		HorrorLightPrivate::GatherIgnored(Player, IgnoredActors);
		const FVector Target = Player->GetActorLocation();

		for (const TWeakObjectPtr<ULightComponent>& LightPtr : Lights)
		{
			const ULightComponent* Light = LightPtr.Get();
			const float Lux = GetLux(Light, Target, IgnoredActors);
			if (Lux <= 0.0f || Light->IsA<UDirectionalLightComponent>())
			{
				continue;
			}

			const float Share = FMath::Clamp(FMath::Sqrt(Lux / FMath::Max(FullyLitLux, 0.01f)), 0.0f, 1.0f);
			const uint8 Value = static_cast<uint8>(60 + 195 * Share);
			DrawDebugLine(World, Light->GetComponentLocation(), Target, FColor(Value, Value, 0), false, 0.15f, 0, 1.0f);
		}
	}
#endif

	return CachedPlayerLevel;
}

// ---------------------------------------------------------------- library

UHorrorLightSubsystem* UHorrorLightLibrary::GetLightSubsystem(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UHorrorLightSubsystem>() : nullptr;
}

float UHorrorLightLibrary::GetLightLevelAt(const UObject* WorldContextObject, FVector Location, const AActor* IgnoreActor)
{
	const UHorrorLightSubsystem* LightSubsystem = GetLightSubsystem(WorldContextObject);
	return LightSubsystem ? LightSubsystem->GetLightLevelAt(Location, IgnoreActor) : 1.0f;
}

float UHorrorLightLibrary::GetPlayerLightLevel(const UObject* WorldContextObject)
{
	UHorrorLightSubsystem* LightSubsystem = GetLightSubsystem(WorldContextObject);
	return LightSubsystem ? LightSubsystem->GetPlayerLightLevel() : 1.0f;
}

void UHorrorLightLibrary::SetAmbientLightLevel(const UObject* WorldContextObject, float Level)
{
	if (UHorrorLightSubsystem* LightSubsystem = GetLightSubsystem(WorldContextObject))
	{
		LightSubsystem->AmbientLightLevel = FMath::Clamp(Level, 0.0f, 1.0f);
	}
}

ALightItem* UHorrorLightLibrary::GetCarriedLight(const APawn* Pawn)
{
	if (!Pawn)
	{
		return nullptr;
	}

	TArray<AActor*> Attached;
	Pawn->GetAttachedActors(Attached, true, true);
	for (AActor* Actor : Attached)
	{
		ALightItem* LightItem = Cast<ALightItem>(Actor);
		if (LightItem && LightItem->IsOn() && !LightItem->IsHidden())
		{
			return LightItem;
		}
	}

	return nullptr;
}

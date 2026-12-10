// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/WorldSubsystem.h"
#include "HorrorLightLevel.generated.h"

class ALightItem;
class APawn;
class ULightComponent;

/**
 *  How lit a place is, for AI sight (dark corners hide the player). Estimated from the level's lights, not
 *  read from the rendered image: every visible point / spot / rect light (and directional light) in range adds
 *  its illuminance - intensity converted to candelas, inverse square falloff with the attenuation radius,
 *  the spot cone, the light color - if a Visibility line from the light reaches the place (shadows).
 *  Lux are mapped to a 0..1 level (sqrt, so dim light already counts), plus AmbientLightLevel.
 *
 *  Lights carried by the player (the flashlight) don't light the player here; the stalker handles them
 *  separately (a switched-on light gives its holder away, its beam in the stalker's face even more).
 *  Lamps switched off / without power (ULampComponent) are invisible lights, so they don't count.
 *  Lumen bounce light and emissive surfaces are not counted: AmbientLightLevel stands in for them.
 *
 *  Debug: console "Horror.Light.Debug 1" draws a line from every light that reaches the player
 *  (brighter = more) and the level above the stalker (with "Horror.Stalker.Debug 1").
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorLightSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** 0 (pitch dark) .. 1 (well lit) at Location. Lights on IgnoreActor or attached to it don't count, nor block */
	float GetLightLevelAt(const FVector& Location, const AActor* IgnoreActor) const;

	/** The local player's light level (chest and head), cached for 0.1 s */
	float GetPlayerLightLevel();

	/** Light everywhere, even with no lamp in range (bounce light, moonlight through windows). Scripts may change it */
	UPROPERTY(BlueprintReadWrite, Category = "Light Level")
	float AmbientLightLevel = 0.05f;

	/** Illuminance (lux) that counts as fully lit. A 60 W bulb gives ~15 lux at 2 m */
	UPROPERTY(BlueprintReadWrite, Category = "Light Level")
	float FullyLitLux = 10.0f;

private:

	/** Re-collects the world's light components (once a second) */
	void RefreshLights() const;

	/** Lux from one light at Location (0 when out of range, outside the cone or in shadow) */
	float GetLux(const ULightComponent* Light, const FVector& Location, const TArray<const AActor*>& IgnoredActors) const;

	mutable TArray<TWeakObjectPtr<ULightComponent>> Lights;
	mutable double LightsRefreshTime = -100.0;

	float CachedPlayerLevel = 1.0f;
	double CachedPlayerTime = -100.0;
};

/** Blueprint / C++ access to light levels */
UCLASS()
class HORRORTEMPLATE_API UHorrorLightLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** 0 (pitch dark) .. 1 (well lit) at Location. Lights on IgnoreActor (and attached to it) don't count */
	UFUNCTION(BlueprintPure, Category = "Light Level", meta = (WorldContext = "WorldContextObject"))
	static float GetLightLevelAt(const UObject* WorldContextObject, FVector Location, const AActor* IgnoreActor = nullptr);

	/** How lit the player is (0..1), without their own lights */
	UFUNCTION(BlueprintPure, Category = "Light Level", meta = (WorldContext = "WorldContextObject"))
	static float GetPlayerLightLevel(const UObject* WorldContextObject);

	/** Base light everywhere (0..1, default 0.05): darker nights, brighter days */
	UFUNCTION(BlueprintCallable, Category = "Light Level", meta = (WorldContext = "WorldContextObject"))
	static void SetAmbientLightLevel(const UObject* WorldContextObject, float Level);

	/** A switched-on light (flashlight, lamp) held by Pawn, or null */
	UFUNCTION(BlueprintPure, Category = "Light Level")
	static ALightItem* GetCarriedLight(const APawn* Pawn);

	UFUNCTION(BlueprintPure, Category = "Light Level", meta = (WorldContext = "WorldContextObject"))
	static UHorrorLightSubsystem* GetLightSubsystem(const UObject* WorldContextObject);
};

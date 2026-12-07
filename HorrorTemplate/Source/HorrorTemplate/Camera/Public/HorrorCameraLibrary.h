// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"
#include "HorrorCameraLibrary.generated.h"

class UCameraShakeBase;

/**
 *  On-demand camera effects for the local player, callable from anywhere: Blueprints,
 *  level scripts, dialogue actions, quest reactions.
 *
 *  Every shake goes through CameraShakeIntensity, a global multiplier meant for an
 *  accessibility setting ("camera shake: 0-100%") once there is a settings menu.
 *  Ready-made shakes: UHorrorShake_Impact / _Rumble / _Fear (HorrorCameraShakes.h).
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorCameraLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  Plays a camera shake on the local player's camera.
	 *  Returns the running instance - keep it to stop a looping shake (e.g. Horror Shake: Fear) later
	 */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static UCameraShakeBase* PlayCameraShake(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, float Scale = 1.0f, int32 PlayerIndex = 0);

	/**
	 *  Plays a shake that gets weaker with the camera's distance from Epicenter: full strength
	 *  within InnerRadius, nothing beyond OuterRadius, Falloff shapes the curve in between
	 *  (1 = linear). Use for things happening in the world: a slammed door, a falling shelf
	 */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "Falloff,PlayerIndex"))
	static UCameraShakeBase* PlayCameraShakeAtLocation(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, FVector Epicenter, float InnerRadius = 300.0f, float OuterRadius = 1500.0f, float Scale = 1.0f, float Falloff = 1.0f, int32 PlayerIndex = 0);

	/** Stops one running shake. bImmediately = false lets it blend out */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static void StopCameraShake(const UObject* WorldContextObject, UCameraShakeBase* ShakeInstance, bool bImmediately = false, int32 PlayerIndex = 0);

	/** Stops every running shake of this class. bImmediately = false lets them blend out */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static void StopCameraShakesOfClass(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake, bool bImmediately = false, int32 PlayerIndex = 0);

	/** Stops every running shake. bImmediately = false lets them blend out */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake", meta = (WorldContext = "WorldContextObject", AdvancedDisplay = "PlayerIndex"))
	static void StopAllCameraShakes(const UObject* WorldContextObject, bool bImmediately = false, int32 PlayerIndex = 0);

	/** Global multiplier for every shake played through this library, 0 (off) to 2. Not saved yet - a settings menu will store it */
	UFUNCTION(BlueprintCallable, Category="Camera|Shake")
	static void SetCameraShakeIntensity(float NewIntensity);

	/** Returns the global shake multiplier */
	UFUNCTION(BlueprintPure, Category="Camera|Shake")
	static float GetCameraShakeIntensity();
};

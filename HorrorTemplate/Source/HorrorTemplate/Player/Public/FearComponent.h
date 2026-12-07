// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/Scene.h"
#include "SaveKitSaveable.h"
#include "FearComponent.generated.h"

class UAudioComponent;
class UCameraShakeBase;
class UMaterialParameterCollection;
class UPostProcessComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFearChangedSignature, float, Fear);

/**
 *  How scared the player is, 0..1, and what that does to the screen and sound.
 *
 *  Fear = BaseFear (story level, set with Set Base Fear, saved) + spikes (Add Fear, e.g. a jumpscare)
 *  that decay back down at SpikeDecayPerSecond. The shown value follows it smoothly
 *  (fast up, slow down).
 *
 *  Effects, all scaled by Fear:
 *   - FearPostProcess: post process settings reached at full fear (vignette, chromatic aberration,
 *     film grain, desaturation by default; edit any setting). Applied by an unbound post process
 *     component with weight = Fear, on top of the level's volumes;
 *   - FearParameterCollection: writes Fear into a Material Parameter Collection scalar
 *     (FearParameterName), so post process materials such as M_PP_VHS can react (distortion, blur);
 *   - HeartbeatSound: a looping sound faded in above HeartbeatThreshold, louder with fear;
 *   - FearShake: a looping camera shake started above ShakeStartFear, stopped below ShakeStopFear,
 *     its scale following fear.
 *
 *  Lives on the player pawn. Ticks only while the value changes.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UFearComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UFearComponent();

	/** The player pawn's fear component, or null */
	UFUNCTION(BlueprintPure, Category = "Fear", meta = (WorldContext = "WorldContextObject"))
	static UFearComponent* GetPlayerFear(const UObject* WorldContextObject, int32 PlayerIndex = 0);

	/** Lasting fear level from the story (e.g. 0.3 once the power is out). Saved */
	UFUNCTION(BlueprintCallable, Category = "Fear")
	void SetBaseFear(float NewBaseFear);

	/** A spike on top of the base, e.g. 0.6 for a jumpscare. Decays back to the base */
	UFUNCTION(BlueprintCallable, Category = "Fear")
	void AddFear(float Amount);

	/** Base and spikes back to 0 */
	UFUNCTION(BlueprintCallable, Category = "Fear")
	void ClearFear();

	/** Current (shown) fear, 0..1 */
	UFUNCTION(BlueprintPure, Category = "Fear")
	float GetFear() const { return CurrentFear; }

	UFUNCTION(BlueprintPure, Category = "Fear")
	float GetBaseFear() const { return BaseFear; }

	/** Fires when the shown fear changes */
	UPROPERTY(BlueprintAssignable, Category = "Fear")
	FFearChangedSignature OnFearChanged;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** Lasting fear level. Saved */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Fear", meta = (ClampMin = 0, ClampMax = 1))
	float BaseFear = 0.0f;

	/** How fast spikes fall back, fear per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear", meta = (ClampMin = 0))
	float SpikeDecayPerSecond = 0.12f;

	/** How fast the shown fear rises / falls towards the target (FInterpTo speed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear", meta = (ClampMin = 0.1))
	float RiseSpeed = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear", meta = (ClampMin = 0.1))
	float FallSpeed = 1.5f;

	// --- post process

	/** Post process settings at full fear. Only ticked (overridden) settings apply */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Post Process")
	FPostProcessSettings FearPostProcess;

	/** Priority of the fear post process, above the level's volumes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Post Process")
	float PostProcessPriority = 10.0f;

	/** Material Parameter Collection that gets the fear value. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Post Process")
	TObjectPtr<UMaterialParameterCollection> FearParameterCollection;

	/** Scalar parameter name in FearParameterCollection */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Post Process")
	FName FearParameterName = TEXT("Fear");

	// --- heartbeat

	/** Looping heartbeat. Make the sound asset loop. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Heartbeat")
	TObjectPtr<USoundBase> HeartbeatSound;

	/** Fear at which the heartbeat starts to be heard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Heartbeat", meta = (ClampMin = 0, ClampMax = 1))
	float HeartbeatThreshold = 0.3f;

	/** Heartbeat volume at full fear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Heartbeat", meta = (ClampMin = 0))
	float HeartbeatMaxVolume = 1.0f;

	// --- camera shake

	/** Looping shake while scared. Empty = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Camera Shake")
	TSubclassOf<UCameraShakeBase> FearShake;

	/** Fear at which the shake starts / stops (stop lower than start, so it doesn't flicker on and off) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Camera Shake", meta = (ClampMin = 0, ClampMax = 1))
	float ShakeStartFear = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fear|Camera Shake", meta = (ClampMin = 0, ClampMax = 1))
	float ShakeStopFear = 0.35f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** Pushes CurrentFear into every effect */
	void ApplyFear();

	/** Starts ticking until the shown fear settles */
	void WakeUp();

	float GetTargetFear() const { return FMath::Clamp(BaseFear + SpikeFear, 0.0f, 1.0f); }

	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Heartbeat;

	UPROPERTY(Transient)
	TObjectPtr<UCameraShakeBase> ShakeInstance;

	float SpikeFear = 0.0f;
	float CurrentFear = 0.0f;
};

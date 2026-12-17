// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "LampComponent.generated.h"

class UAudioComponent;
class ULightComponent;
class UMaterialInstanceDynamic;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLampLitChangedSignature, bool, bIsLit);

/**
 *  Turns any lamp actor into a switchable, power-aware, flickering lamp. Add it to a lamp Blueprint.
 *
 *  Controls every light component of its actor (visibility + intensity; the lights must be Movable
 *  or Stationary) and the glow of its meshes: materials with a scalar parameter EmissiveParameterName
 *  (default "EmissiveStrength") get it scaled with the light - multiply the bulb's emissive colour by it.
 *
 *  Lit = switched on (ALightSwitch or Set Switched On) AND its Circuit has power (UPowerSubsystem,
 *  AFuseBox) AND not burnt out. Losing power sputters for PowerLossFlickerTime, then goes dark;
 *  power coming back sputters briefly, then stays on.
 *
 *  Flicker(Duration) for a scripted moment, Flicker(Duration, bBurnOut=true) for a bulb that dies,
 *  bBroken for a lamp that keeps flickering. Ticks only while flickering. The switched-on state is
 *  saved by the light switch; scripted changes (burn out, broken) aren't saved.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API ULampComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	ULampComponent();

	/** Switches the lamp on or off (it only lights with power). bInstant: no flicker */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetSwitchedOn(bool bOn, bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "Lamp")
	bool IsSwitchedOn() const { return bSwitchedOn; }

	/** Switched on, powered and not burnt out */
	UFUNCTION(BlueprintPure, Category = "Lamp")
	bool IsLit() const { return bLit; }

	/** Flickers for Duration seconds (only while lit). bBurnOut: the bulb dies at the end and stays dark */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void Flicker(float Duration = 1.0f, bool bBurnOut = false);

	/** A burnt-out bulb stays dark whatever the switch says. False = bulb replaced */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetBurntOut(bool bNewBurntOut);

	UFUNCTION(BlueprintPure, Category = "Lamp")
	bool IsBurntOut() const { return bBurntOut; }

	/** A broken lamp flickers on and off as long as it is lit */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetBroken(bool bNewBroken);

	UPROPERTY(BlueprintAssignable, Category = "Lamp")
	FLampLitChangedSignature OnLitChanged;

protected:

	/** Power circuit, e.g. Power.House.Ground. Empty = always powered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	FGameplayTag Circuit;

	/** Switched on when the level starts (a linked ALightSwitch overrides this with its own state) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bStartSwitchedOn = true;

	/** Keeps flickering while lit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bBroken = false;

	/** Scalar material parameter scaled with the light (glowing bulb). None = meshes untouched */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	FName EmissiveParameterName = TEXT("EmissiveStrength");

	/** Sputter before going dark when the power is cut */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker", meta = (ClampMin = 0, Units = "s"))
	float PowerLossFlickerTime = 0.7f;

	/** Sputter when the power comes back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker", meta = (ClampMin = 0, Units = "s"))
	float PowerOnFlickerTime = 0.35f;

	/** Shortest / longest time one flicker state (dim or bright) lasts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker", meta = (ClampMin = 0.01, Units = "s"))
	float FlickerStepMin = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker", meta = (ClampMin = 0.01, Units = "s"))
	float FlickerStepMax = 0.14f;

	/** Share of flicker steps that go (almost) dark, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker", meta = (ClampMin = 0, ClampMax = 1))
	float FlickerDarkChance = 0.35f;

	/** Played at the lamp when a flicker starts (electric buzz). Empty = silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Flicker")
	TObjectPtr<USoundBase> FlickerSound;

	/**
	 *  Looping hum at the lamp while it glows; its volume follows the brightness (also while flickering), silent
	 *  when dark. Give the sound asset an attenuation (a small radius), or every lamp hums everywhere. Empty = silent
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Sound")
	TObjectPtr<USoundBase> HumSound;

	/** Hum volume at full brightness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lamp|Sound", meta = (ClampMin = 0))
	float HumVolume = 1.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** Recomputes lit from switch + power + bulb. Power changes sputter unless bInstant. bForce: apply even if unchanged */
	void UpdateLit(bool bInstant, bool bForce = false);

	void HandleCircuitChanged(FGameplayTag ChangedCircuit, bool bPowered, bool bInstant);

	/** Light visibility / intensity and emissive at Brightness (0..1) */
	void ApplyBrightness(float Brightness);

	/** Starts / stops the hum and sets its volume for Brightness (0..1) */
	void UpdateHum(float Brightness);

	/** Duration < 0 = endless (broken lamp). bEndDark: dark when it ends */
	void StartFlicker(float Duration, bool bEndDark);
	void StopFlicker();

	struct FLampLight
	{
		TWeakObjectPtr<ULightComponent> Light;
		float Intensity = 0.0f;
	};

	struct FLampGlow
	{
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
		float Value = 0.0f;
	};

	TArray<FLampLight> Lights;
	TArray<FLampGlow> Glows;

	/** Materials owned by this lamp, kept alive */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

	/** The hum, attached to the lamp actor (made the first time the lamp glows) */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HumComponent;

	FDelegateHandle CircuitHandle;

	float FlickerRemaining = 0.0f;
	float StepRemaining = 0.0f;
	bool bFlickering = false;
	bool bFlickerEndDark = false;
	bool bBurnOutAfterFlicker = false;
	bool bBurntOut = false;
	bool bSwitchedOn = true;
	bool bSwitchSetBeforePlay = false;
	bool bWasPowered = true;
	bool bLit = false;
	bool bInitialized = false;
};

// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HidingComponent.generated.h"

class AActor;
class AHidingSpot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHiddenChangedSignature, bool, bHidden);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBreathChangedSignature, float, Breath, bool, bHoldingBreath);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBreathGaspSignature);

/**
 *  The player's side of hiding (AHidingSpot is the place). Lives on the player pawn.
 *
 *  EnterSpot: the view blends to the spot's camera; the pawn stands invisible and without collision at the
 *  spot's ExitPoint (so saves and AI see it there); movement and interaction are blocked; look input turns the
 *  spot's camera within its limits; LMB peeks; Space holds the breath; Q zooms the spot's camera.
 *  ExitSpot (E / Esc): the view blends back, the pawn is visible again, facing out.
 *
 *  Breath: holding drains it over BreathHoldTime; empty = a gasp (GaspSound + noise for AI) and no holding
 *  again until it is back to MinBreathToHold. It refills over BreathRecoverTime. The HUD shows it from
 *  OnBreathChanged (0..1).
 *
 *  IsHidden() is what AI checks (AStalkerAIController): true from entering until the player starts leaving.
 *  Caught (SetCaught, by the stalker): no leaving, no breath holding, the view inside turns to its face.
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHidingComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UHidingComponent();

	/** Gets into Spot. False when already hiding / busy, or the spot is taken */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	bool EnterSpot(AHidingSpot* Spot);

	/** Gets out of the current spot */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void ExitSpot();

	/** Found by AI: stuck inside (no leaving, peeking or breath holding), the view turns to LookAt */
	void SetCaught(const FVector& LookAt);

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsCaught() const { return bCaught; }

	/** Inside a hiding spot (not while leaving) */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsHidden() const { return bHidden; }

	/** Hidden, or still blending in / out: the player's normal controls are off */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsBusy() const { return bHidden || bTransitioning; }

	/** The camera is flying in or out */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsTransitioning() const { return bTransitioning; }

	UFUNCTION(BlueprintPure, Category = "Hiding")
	AHidingSpot* GetSpot() const { return Spot.Get(); }

	/** LMB held / released while hidden */
	void SetPeeking(bool bPeek);

	/** Called by the hiding spot when its camera has flown in / out */
	void OnSpotEntered();
	void OnSpotExited();

	/** Space held / released while hidden */
	UFUNCTION(BlueprintCallable, Category = "Hiding")
	void SetHoldingBreath(bool bHold);

	/** 1 = full lungs .. 0 = out of breath */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	float GetBreath() const { return Breath; }

	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsHoldingBreath() const { return bHoldingBreath; }

	UPROPERTY(BlueprintAssignable, Category = "Hiding")
	FHiddenChangedSignature OnHiddenChanged;

	/** Every frame the breath changes */
	UPROPERTY(BlueprintAssignable, Category = "Hiding")
	FBreathChangedSignature OnBreathChanged;

	/** Held breath ran out */
	UPROPERTY(BlueprintAssignable, Category = "Hiding")
	FBreathGaspSignature OnGasp;

protected:

	/** Seconds the breath can be held from full */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Breath", meta = (ClampMin = 0.5, Units = "s"))
	float BreathHoldTime = 6.0f;

	/** Seconds to refill from empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Breath", meta = (ClampMin = 0.5, Units = "s"))
	float BreathRecoverTime = 5.0f;

	/** After a gasp the breath can't be held again until it is back to this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Breath", meta = (ClampMin = 0, ClampMax = 1))
	float MinBreathToHold = 0.35f;

	/** Noise of the gasp (AI hearing), tag "Gasp" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding|Breath", meta = (ClampMin = 0, ClampMax = 1))
	float GaspNoiseLoudness = 0.5f;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** Shows / hides the pawn and its attached actors (held items); restores only what it hid */
	void SetPawnHidden(bool bHide);

	TWeakObjectPtr<AHidingSpot> Spot;

	/** Attached actors hidden on enter (stashed items were hidden already and stay so) */
	TArray<TWeakObjectPtr<AActor>> HiddenActors;

	/** Control rotation = the spot's rest view; look input moves it, clamped to the spot's limits each frame */
	FRotator LookBase = FRotator::ZeroRotator;

	float Breath = 1.0f;
	bool bHidden = false;
	bool bTransitioning = false;
	bool bHoldingBreath = false;
	bool bGaspLock = false;
	bool bCaught = false;
};

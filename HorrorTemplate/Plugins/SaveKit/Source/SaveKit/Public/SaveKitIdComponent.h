// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "SaveKitSaveable.h"
#include "Components/ActorComponent.h"
#include "SaveKitIdComponent.generated.h"

UCLASS(ClassGroup = (SaveKit), meta = (BlueprintSpawnableComponent, DisplayName = "SaveKit Id"))
class SAVEKIT_API USaveKitIdComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:
	USaveKitIdComponent();
	
	UFUNCTION(BlueprintPure, Category = "SaveKit")
	FGuid GetSaveId();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ISaveKitSaveable
	virtual void OnSaveDataLoaded_Implementation() override;

private:
	void EnsureId();
	void UpdateRegistration();

	UPROPERTY(SaveGame, VisibleInstanceOnly, Category = "SaveKit")
	FGuid SaveId;

	FGuid RegisteredId;
};
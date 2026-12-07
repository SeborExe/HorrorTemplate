// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "WatchSubsystem.generated.h"

class UWatchableComponent;

/**
 *  Updates every UWatchableComponent in the world on one timer (UpdateInterval, 10 Hz), instead of
 *  each one ticking. The timer runs only while at least one component is registered.
 *  Components register themselves in BeginPlay and leave in EndPlay.
 */
UCLASS()
class HORRORTEMPLATE_API UWatchSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Seconds between two visibility checks */
	static constexpr float UpdateInterval = 0.1f;

	void Register(UWatchableComponent* Watchable);
	void Unregister(UWatchableComponent* Watchable);

	virtual void Deinitialize() override;

protected:

	/** Game and PIE worlds only (not editor previews) */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	void UpdateWatchables();

	TArray<TWeakObjectPtr<UWatchableComponent>> Watchables;
	FTimerHandle UpdateTimer;
	double LastUpdateTime = -1.0;
};

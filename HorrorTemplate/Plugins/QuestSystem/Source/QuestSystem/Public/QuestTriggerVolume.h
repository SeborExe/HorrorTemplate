// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "QuestTriggerVolume.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
struct FHitResult;

/**
 * Drop-in "go to place" trigger: reports EventTag when a player pawn enters the box (server only).
 * With bTriggerOnce it stops after the first report that actually progressed a quest, so entering before the
 * quest is active does not use it up.
 */
UCLASS(Blueprintable)
class QUESTSYSTEM_API AQuestTriggerVolume : public AActor
{
	GENERATED_BODY()

public:
	AQuestTriggerVolume();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FGameplayTagContainer ContextTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Amount = 1;

	/** Ignore AI and physics actors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	bool bOnlyPlayerPawns = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	bool bTriggerOnce = true;

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsConsumed() const { return bConsumed; }

	/** Re-enables a consumed trigger. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void ResetTrigger() { bConsumed = false; }

	/** Called on the server after a report that progressed a quest. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quest")
	void OnQuestTriggered(AActor* TriggeringActor);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	bool bConsumed = false;
};

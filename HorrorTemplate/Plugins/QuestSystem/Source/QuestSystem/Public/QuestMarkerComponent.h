// Quest System plugin

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "QuestMarkerComponent.generated.h"

class UQuestManagerComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQuestMarkerVisibilitySignature, bool, bVisible);

/**
 * Shows a world marker while one of its objectives (or steps) is active. Add it to any actor (NPC, door, pickup),
 * fill ObjectiveTags and implement Show/Hide in Blueprint (spawn a widget, toggle a mesh, etc.) or bind
 * OnMarkerVisibilityChanged. Runs on clients too, no tick.
 */
UCLASS(ClassGroup = (Quest), meta = (BlueprintSpawnableComponent), Blueprintable)
class QUESTSYSTEM_API UQuestMarkerComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UQuestMarkerComponent();

	/** Show while any of these objectives currently accepts events. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Marker")
	FGameplayTagContainer ObjectiveTags;

	/** Also show while an active quest is at any of these steps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Marker")
	FGameplayTagContainer StepTags;

	/** Only consider the tracked quest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest Marker")
	bool bOnlyTrackedQuest = false;

	/** Hide regardless of quest state (e.g. while the actor is out of reach). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest Marker")
	bool bForceHidden = false;

	UFUNCTION(BlueprintCallable, Category = "Quest Marker")
	void SetForceHidden(bool bNewHidden);

	UFUNCTION(BlueprintPure, Category = "Quest Marker")
	bool IsMarkerVisible() const { return bMarkerVisible; }

	/** Re-evaluates visibility now. Called automatically when quest data changes. */
	UFUNCTION(BlueprintCallable, Category = "Quest Marker")
	void RefreshMarker();

	UFUNCTION(BlueprintImplementableEvent, Category = "Quest Marker")
	void ShowMarker();

	UFUNCTION(BlueprintImplementableEvent, Category = "Quest Marker")
	void HideMarker();

	UPROPERTY(BlueprintAssignable, Category = "Quest Marker")
	FQuestMarkerVisibilitySignature OnMarkerVisibilityChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** The manager may replicate after this component begins play; retry for a while. */
	void TryBindToManager();

	UFUNCTION()
	void HandleQuestDataChanged();

	void SetMarkerVisible(bool bNewVisible);

	UPROPERTY(Transient)
	TObjectPtr<UQuestManagerComponent> Manager;

	FTimerHandle BindRetryHandle;
	int32 BindAttempts = 0;
	bool bMarkerVisible = false;
};

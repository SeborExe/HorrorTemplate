// Quest System plugin

#include "QuestMarkerComponent.h"

#include "Engine/World.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "TimerManager.h"

namespace QuestMarkerPrivate
{
	constexpr float BindRetryInterval = 0.25f;
	constexpr int32 MaxBindAttempts = 40; // ~10 s
}

UQuestMarkerComponent::UQuestMarkerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UQuestMarkerComponent::BeginPlay()
{
	Super::BeginPlay();
	TryBindToManager();
}

void UQuestMarkerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BindRetryHandle);
	}

	if (Manager)
	{
		Manager->OnQuestDataChanged.RemoveDynamic(this, &ThisClass::HandleQuestDataChanged);
		Manager = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UQuestMarkerComponent::TryBindToManager()
{
	Manager = UQuestFunctionLibrary::GetQuestManager(this);
	if (Manager)
	{
		Manager->OnQuestDataChanged.AddUniqueDynamic(this, &ThisClass::HandleQuestDataChanged);
		RefreshMarker();
		return;
	}

	UWorld* World = GetWorld();
	if (World && ++BindAttempts < QuestMarkerPrivate::MaxBindAttempts)
	{
		World->GetTimerManager().SetTimer(BindRetryHandle, FTimerDelegate::CreateUObject(this, &ThisClass::TryBindToManager), QuestMarkerPrivate::BindRetryInterval, false);
	}
	else
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("%s: no quest manager found, marker stays hidden."), *GetPathNameSafe(this));
	}
}

void UQuestMarkerComponent::HandleQuestDataChanged()
{
	RefreshMarker();
}

void UQuestMarkerComponent::RefreshMarker()
{
	bool bShouldShow = false;
	if (Manager && !bForceHidden)
	{
		bShouldShow = (!ObjectiveTags.IsEmpty() && Manager->GetActiveObjectiveTags(bOnlyTrackedQuest).HasAnyExact(ObjectiveTags))
			|| (!StepTags.IsEmpty() && Manager->GetActiveStepTags(bOnlyTrackedQuest).HasAnyExact(StepTags));
	}

	SetMarkerVisible(bShouldShow);
}

void UQuestMarkerComponent::SetForceHidden(bool bNewHidden)
{
	bForceHidden = bNewHidden;
	RefreshMarker();
}

void UQuestMarkerComponent::SetMarkerVisible(bool bNewVisible)
{
	if (bNewVisible == bMarkerVisible)
	{
		return;
	}

	bMarkerVisible = bNewVisible;
	if (bNewVisible)
	{
		ShowMarker();
	}
	else
	{
		HideMarker();
	}
	OnMarkerVisibilityChanged.Broadcast(bNewVisible);
}

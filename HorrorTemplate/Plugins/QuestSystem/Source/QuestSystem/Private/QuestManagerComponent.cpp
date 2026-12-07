// Quest System plugin

#include "QuestManagerComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "QuestDatabase.h"
#include "QuestDefinition.h"
#include "QuestObjectives.h"
#include "QuestSettings.h"
#include "TimerManager.h"

/**
 * Every public mutating call opens a scope. When the outermost scope closes, pending evaluations run (auto-start,
 * passive objectives, fail tags) until the state is stable, and only then are the delegates broadcast.
 * This keeps handlers from ever seeing a half-updated quest and lets them call back into the component safely.
 */
struct FQuestManagerScope
{
	explicit FQuestManagerScope(UQuestManagerComponent& InManager)
		: Manager(InManager)
	{
		++Manager.ProcessingDepth;
	}

	~FQuestManagerScope()
	{
		if (--Manager.ProcessingDepth == 0)
		{
			Manager.OnOutermostScopeEnd();
		}
	}

	FQuestManagerScope(const FQuestManagerScope&) = delete;
	FQuestManagerScope& operator=(const FQuestManagerScope&) = delete;

private:
	UQuestManagerComponent& Manager;
};

namespace QuestManagerPrivate
{
	/** Guards against tag ping-pong between quests (A grants X, X fails B, B's fail tag restarts A...). */
	constexpr int32 MaxEvaluationPasses = 32;

	/** Guards against step graphs that loop without ever waiting for the player. */
	constexpr int32 MaxTransitionsPerOperation = 256;

	static FString TagToString(const FGameplayTag& Tag)
	{
		return Tag.IsValid() ? Tag.ToString() : FString(TEXT("None"));
	}

	static FString StatusToString(EQuestStatus Status)
	{
		return StaticEnum<EQuestStatus>()->GetNameStringByValue(static_cast<int64>(Status));
	}
}

// =====================================================================================================================
// FQuestInstance / FQuestInstanceArray
// =====================================================================================================================

const FQuestStep* FQuestInstance::GetCurrentStep() const
{
	return Definition ? Definition->GetStep(StepIndex) : nullptr;
}

void FQuestInstance::PreReplicatedRemove(const FQuestInstanceArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->HandleReplicatedRemove(*this);
	}
}

void FQuestInstance::PostReplicatedAdd(const FQuestInstanceArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->HandleReplicatedAdd(*this);
	}
}

void FQuestInstance::PostReplicatedChange(const FQuestInstanceArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->HandleReplicatedChange(*this);
	}
}

void FQuestInstanceArray::PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& Parameters)
{
	if (Owner)
	{
		Owner->BroadcastPendingNotifications();
	}
}

// =====================================================================================================================
// Lifecycle
// =====================================================================================================================

UQuestManagerComponent::UQuestManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	QuestInstances.Owner = this;
}

void UQuestManagerComponent::PostInitProperties()
{
	Super::PostInitProperties();

	// Property initialization copies the archetype's array struct, including its Owner pointer. Point it back at us.
	QuestInstances.Owner = this;
}

void UQuestManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	QuestInstances.Owner = this;

	if (DatabaseOverride)
	{
		CachedDatabase = DatabaseOverride;
	}
	else if (const UQuestSettings* Settings = GetDefault<UQuestSettings>())
	{
		CachedDatabase = Settings->GetQuestDatabase();
	}

	if (!CachedDatabase)
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("%s: no quest database (Project Settings > Game > Quest System). StartQuestByTag, auto-start and save loading will not find quests."), *GetPathNameSafe(this));
	}

	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	if (!InitialGrantedTags.IsEmpty())
	{
		FQuestManagerScope Scope(*this);
		GrantTagsInternal(InitialGrantedTags);
		// Evaluation waits for RefreshQuests (next tick, or manual when bEvaluateOnBeginPlay is off).
		bEvaluationPending = false;
	}

	if (bEvaluateOnBeginPlay)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				RefreshQuests();
			}));
		}
	}
}

void UQuestManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UQuestManagerComponent, QuestInstances);
	DOREPLIFETIME(UQuestManagerComponent, GrantedTags);
	DOREPLIFETIME(UQuestManagerComponent, TrackedQuestTag);
}

// =====================================================================================================================
// Helpers
// =====================================================================================================================

bool UQuestManagerComponent::CheckAuthority(const TCHAR* Context) const
{
	const AActor* OwnerActor = GetOwner();
	if (OwnerActor && OwnerActor->HasAuthority())
	{
		return true;
	}

	UE_LOG(LogQuestSystem, Warning, TEXT("%s called without authority on %s - ignored. Quest state can only change on the server."), Context, *GetPathNameSafe(this));
	return false;
}

bool UQuestManagerComponent::IsVerbose() const
{
	const UQuestSettings* Settings = GetDefault<UQuestSettings>();
	return Settings && Settings->bVerboseLogging;
}

int32 UQuestManagerComponent::FindInstanceIndex(const FGameplayTag& QuestTag) const
{
	if (!QuestTag.IsValid())
	{
		return INDEX_NONE;
	}

	return QuestInstances.Items.IndexOfByPredicate([&QuestTag](const FQuestInstance& Instance)
	{
		return Instance.QuestTag == QuestTag;
	});
}

const FQuestInstance* UQuestManagerComponent::FindInstance(const FGameplayTag& QuestTag) const
{
	const int32 Index = FindInstanceIndex(QuestTag);
	return Index != INDEX_NONE ? &QuestInstances.Items[Index] : nullptr;
}

TArray<FGameplayTag> UQuestManagerComponent::GetActiveQuestTagsInternal() const
{
	TArray<FGameplayTag> Result;
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (Instance.Status == EQuestStatus::Active)
		{
			Result.Add(Instance.QuestTag);
		}
	}
	return Result;
}

UQuestDatabase* UQuestManagerComponent::GetDatabase() const
{
	if (CachedDatabase)
	{
		return CachedDatabase;
	}
	if (DatabaseOverride)
	{
		return DatabaseOverride;
	}
	const UQuestSettings* Settings = GetDefault<UQuestSettings>();
	return Settings ? Settings->GetQuestDatabase() : nullptr;
}

UQuestDefinition* UQuestManagerComponent::FindQuestDefinition(FGameplayTag QuestTag) const
{
	if (const FQuestInstance* Instance = FindInstance(QuestTag))
	{
		if (Instance->Definition)
		{
			return Instance->Definition;
		}
	}

	const UQuestDatabase* Database = GetDatabase();
	return Database ? Database->FindQuest(QuestTag) : nullptr;
}

// =====================================================================================================================
// Quest flow - public
// =====================================================================================================================

bool UQuestManagerComponent::StartQuest(UQuestDefinition* Quest, bool bIgnoreRequirements)
{
	if (!CheckAuthority(TEXT("StartQuest")) || !Quest)
	{
		return false;
	}

	if (!bIgnoreRequirements && !CanStartQuest(Quest))
	{
		if (IsVerbose())
		{
			UE_LOG(LogQuestSystem, Log, TEXT("StartQuest %s: requirements not met or quest not startable."), *QuestManagerPrivate::TagToString(Quest->QuestTag));
		}
		return false;
	}

	FQuestManagerScope Scope(*this);
	return StartQuestInternal(Quest);
}

bool UQuestManagerComponent::StartQuestByTag(FGameplayTag QuestTag, bool bIgnoreRequirements)
{
	UQuestDefinition* Quest = FindQuestDefinition(QuestTag);
	if (!Quest)
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("StartQuestByTag: quest %s not found in the database."), *QuestManagerPrivate::TagToString(QuestTag));
		return false;
	}
	return StartQuest(Quest, bIgnoreRequirements);
}

bool UQuestManagerComponent::ReportEvent(FGameplayTag EventTag, const FGameplayTagContainer& ContextTags, int32 Amount)
{
	return ReportEventStruct(FQuestEvent(EventTag, Amount, ContextTags));
}

bool UQuestManagerComponent::ReportEventStruct(const FQuestEvent& Event)
{
	if (!CheckAuthority(TEXT("ReportEvent")))
	{
		return false;
	}

	if (!Event.EventTag.IsValid())
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("ReportEvent: invalid EventTag."));
		return false;
	}

	FQuestManagerScope Scope(*this);

	bool bAnyProgress = false;
	for (const FGameplayTag& QuestTag : GetActiveQuestTagsInternal())
	{
		const int32 Index = FindInstanceIndex(QuestTag);
		if (Index != INDEX_NONE)
		{
			bAnyProgress |= ApplyEventToQuest(Index, Event);
		}
	}

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Event %s x%d [%s] -> %s"), *Event.EventTag.ToString(), Event.Amount, *Event.ContextTags.ToStringSimple(), bAnyProgress ? TEXT("progress") : TEXT("no match"));
	}

	return bAnyProgress;
}


bool UQuestManagerComponent::CompleteObjective(FGameplayTag QuestTag, FGameplayTag ObjectiveTag)
{
	if (!CheckAuthority(TEXT("CompleteObjective")) || !ObjectiveTag.IsValid())
	{
		return false;
	}

	FQuestManagerScope Scope(*this);

	TArray<FGameplayTag> Targets;
	if (QuestTag.IsValid())
	{
		Targets.Add(QuestTag);
	}
	else
	{
		Targets = GetActiveQuestTagsInternal();
	}

	bool bAny = false;
	for (const FGameplayTag& Target : Targets)
	{
		const int32 Index = FindInstanceIndex(Target);
		if (Index == INDEX_NONE)
		{
			continue;
		}

		{
			FQuestInstance& Instance = QuestInstances.Items[Index];
			const FQuestStep* Step = Instance.GetCurrentStep();
			if (Instance.Status != EQuestStatus::Active || !Step)
			{
				continue;
			}

			const int32 ObjectiveIndex = Step->FindObjectiveIndex(ObjectiveTag);
			const FQuestObjective* Objective = Step->GetObjective(ObjectiveIndex);
			if (!Objective || !Instance.Objectives.IsValidIndex(ObjectiveIndex) || Instance.Objectives[ObjectiveIndex].bCompleted)
			{
				continue;
			}

			FQuestObjectiveState NewState;
			NewState.CurrentCount = Objective->GetTargetCount();
			NewState.bCompleted = true;
			SetObjectiveState(Instance, ObjectiveIndex, NewState);
			bAny = true;
		}

		TryCompleteStep(Index);
	}

	return bAny;
}

bool UQuestManagerComponent::CompleteCurrentStep(FGameplayTag QuestTag)
{
	if (!CheckAuthority(TEXT("CompleteCurrentStep")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);

	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE || QuestInstances.Items[Index].Status != EQuestStatus::Active || !QuestInstances.Items[Index].GetCurrentStep())
	{
		return false;
	}

	{
		FQuestInstance& Instance = QuestInstances.Items[Index];
		const FQuestStep* Step = Instance.GetCurrentStep();
		for (int32 ObjectiveIndex = 0; ObjectiveIndex < Instance.Objectives.Num(); ++ObjectiveIndex)
		{
			const FQuestObjective* Objective = Step->GetObjective(ObjectiveIndex);
			if (Objective && !Instance.Objectives[ObjectiveIndex].bCompleted)
			{
				FQuestObjectiveState NewState;
				NewState.CurrentCount = Objective->GetTargetCount();
				NewState.bCompleted = true;
				SetObjectiveState(Instance, ObjectiveIndex, NewState);
			}
		}
	}

	CompleteStep(Index);
	return true;
}

bool UQuestManagerComponent::SetQuestStep(FGameplayTag QuestTag, FGameplayTag StepTag)
{
	const FQuestInstance* Instance = FindInstance(QuestTag);
	const int32 StepIndex = (Instance && Instance->Definition) ? Instance->Definition->FindStepIndexByTag(StepTag) : INDEX_NONE;
	if (StepIndex == INDEX_NONE)
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("SetQuestStep: quest %s has no step %s."), *QuestManagerPrivate::TagToString(QuestTag), *QuestManagerPrivate::TagToString(StepTag));
		return false;
	}
	return SetQuestStepByIndex(QuestTag, StepIndex);
}

bool UQuestManagerComponent::SetQuestStepByIndex(FGameplayTag QuestTag, int32 StepIndex)
{
	if (!CheckAuthority(TEXT("SetQuestStep")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);

	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	const FQuestInstance& Instance = QuestInstances.Items[Index];
	if (Instance.Status != EQuestStatus::Active || !Instance.Definition || !Instance.Definition->GetStep(StepIndex))
	{
		return false;
	}

	EnterStep(Index, StepIndex);
	return true;
}

bool UQuestManagerComponent::CompleteQuest(FGameplayTag QuestTag)
{
	if (!CheckAuthority(TEXT("CompleteQuest")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);
	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE || QuestInstances.Items[Index].Status != EQuestStatus::Active)
	{
		return false;
	}

	FinishQuestInternal(Index, EQuestStatus::Completed);
	return true;
}

bool UQuestManagerComponent::FailQuest(FGameplayTag QuestTag)
{
	if (!CheckAuthority(TEXT("FailQuest")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);
	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE || QuestInstances.Items[Index].Status != EQuestStatus::Active)
	{
		return false;
	}

	FinishQuestInternal(Index, EQuestStatus::Failed);
	return true;
}

bool UQuestManagerComponent::AbandonQuest(FGameplayTag QuestTag)
{
	if (!CheckAuthority(TEXT("AbandonQuest")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);
	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	const FQuestInstance& Instance = QuestInstances.Items[Index];
	if (Instance.Status != EQuestStatus::Active || (Instance.Definition && !Instance.Definition->bCanBeAbandoned))
	{
		return false;
	}

	FinishQuestInternal(Index, EQuestStatus::Abandoned);
	return true;
}

bool UQuestManagerComponent::ResetQuest(FGameplayTag QuestTag, bool bRemoveGrantedQuestTag)
{
	if (!CheckAuthority(TEXT("ResetQuest")))
	{
		return false;
	}

	FQuestManagerScope Scope(*this);
	const int32 Index = FindInstanceIndex(QuestTag);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	QuestInstances.Items.RemoveAt(Index);
	QuestInstances.MarkArrayDirty();

	if (TrackedQuestTag == QuestTag)
	{
		SetTrackedInternal(FGameplayTag());
	}
	if (bRemoveGrantedQuestTag)
	{
		RemoveTagInternal(QuestTag);
	}

	Notify(FQuestPendingNotification::EType::Updated, QuestTag);
	UE_LOG(LogQuestSystem, Log, TEXT("Quest %s reset."), *QuestTag.ToString());
	return true;
}

void UQuestManagerComponent::RefreshQuests()
{
	if (!CheckAuthority(TEXT("RefreshQuests")))
	{
		return;
	}

	FQuestManagerScope Scope(*this);
	bEvaluationPending = true;
}

// =====================================================================================================================
// Granted tags
// =====================================================================================================================

void UQuestManagerComponent::GrantTag(FGameplayTag Tag)
{
	if (!CheckAuthority(TEXT("GrantTag")))
	{
		return;
	}
	FQuestManagerScope Scope(*this);
	GrantTagInternal(Tag);
}

void UQuestManagerComponent::GrantTags(const FGameplayTagContainer& Tags)
{
	if (!CheckAuthority(TEXT("GrantTags")))
	{
		return;
	}
	FQuestManagerScope Scope(*this);
	GrantTagsInternal(Tags);
}

void UQuestManagerComponent::RemoveTag(FGameplayTag Tag)
{
	if (!CheckAuthority(TEXT("RemoveTag")))
	{
		return;
	}
	FQuestManagerScope Scope(*this);
	RemoveTagInternal(Tag);
}

void UQuestManagerComponent::RemoveTags(const FGameplayTagContainer& Tags)
{
	if (!CheckAuthority(TEXT("RemoveTags")))
	{
		return;
	}
	FQuestManagerScope Scope(*this);
	RemoveTagsInternal(Tags);
}

void UQuestManagerComponent::GrantTagInternal(const FGameplayTag& Tag)
{
	if (!Tag.IsValid() || GrantedTags.HasTagExact(Tag))
	{
		return;
	}

	GrantedTags.AddTag(Tag);
	Notify(FQuestPendingNotification::EType::TagGranted, Tag);
	bEvaluationPending = true;

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Granted tag %s"), *Tag.ToString());
	}
}

void UQuestManagerComponent::GrantTagsInternal(const FGameplayTagContainer& Tags)
{
	for (const FGameplayTag& Tag : Tags)
	{
		GrantTagInternal(Tag);
	}
}

void UQuestManagerComponent::RemoveTagInternal(const FGameplayTag& Tag)
{
	if (!Tag.IsValid() || !GrantedTags.HasTagExact(Tag))
	{
		return;
	}

	GrantedTags.RemoveTag(Tag);
	Notify(FQuestPendingNotification::EType::TagRemoved, Tag);
	bEvaluationPending = true;

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Removed tag %s"), *Tag.ToString());
	}
}

void UQuestManagerComponent::RemoveTagsInternal(const FGameplayTagContainer& Tags)
{
	for (const FGameplayTag& Tag : Tags)
	{
		RemoveTagInternal(Tag);
	}
}

// =====================================================================================================================
// Tracking
// =====================================================================================================================

void UQuestManagerComponent::SetTrackedQuest(FGameplayTag QuestTag)
{
	if (QuestTag == TrackedQuestTag)
	{
		return;
	}
	if (QuestTag.IsValid() && !IsQuestActive(QuestTag))
	{
		return;
	}

	const AActor* OwnerActor = GetOwner();
	if (OwnerActor && OwnerActor->HasAuthority())
	{
		FQuestManagerScope Scope(*this);
		SetTrackedInternal(QuestTag);
	}
	else
	{
		// Client-local UI choice. It is overwritten only if the server changes its own tracked quest.
		const FGameplayTag Old = TrackedQuestTag;
		TrackedQuestTag = QuestTag;
		Notify(FQuestPendingNotification::EType::TrackedChanged, QuestTag);
		Notify(FQuestPendingNotification::EType::Updated, Old);
		Notify(FQuestPendingNotification::EType::Updated, QuestTag);
		BroadcastPendingNotifications();
	}
}

void UQuestManagerComponent::SetTrackedInternal(const FGameplayTag& QuestTag)
{
	if (TrackedQuestTag == QuestTag)
	{
		return;
	}

	const FGameplayTag Old = TrackedQuestTag;
	TrackedQuestTag = QuestTag;
	Notify(FQuestPendingNotification::EType::TrackedChanged, QuestTag);
	Notify(FQuestPendingNotification::EType::Updated, Old);
	Notify(FQuestPendingNotification::EType::Updated, QuestTag);
}


// =====================================================================================================================
// Quest flow - internal
// =====================================================================================================================

bool UQuestManagerComponent::StartQuestInternal(UQuestDefinition* Quest)
{
	if (!Quest || !Quest->QuestTag.IsValid())
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("StartQuest: quest %s has no QuestTag."), *GetNameSafe(Quest));
		return false;
	}
	if (Quest->Steps.IsEmpty())
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("StartQuest: quest %s has no steps. Open its graph and connect Start to a step."), *Quest->QuestTag.ToString());
		return false;
	}

	int32 Index = FindInstanceIndex(Quest->QuestTag);
	if (Index != INDEX_NONE && QuestInstances.Items[Index].Status == EQuestStatus::Active)
	{
		return false;
	}
	if (Index == INDEX_NONE)
	{
		Index = QuestInstances.Items.AddDefaulted();
	}

	{
		FQuestInstance& Instance = QuestInstances.Items[Index];
		Instance.Definition = Quest;
		Instance.QuestTag = Quest->QuestTag;
		Instance.Status = EQuestStatus::Active;
		Instance.StepIndex = INDEX_NONE;
		Instance.Objectives.Reset();
		Instance.BranchStates.Reset();
		QuestInstances.MarkItemDirty(Instance);
	}

	UE_LOG(LogQuestSystem, Log, TEXT("Quest %s started."), *Quest->QuestTag.ToString());

	Notify(FQuestPendingNotification::EType::Started, Quest->QuestTag);
	GrantTagsInternal(Quest->TagsToGrantOnStart);

	if (Quest->bAutoTrack && !TrackedQuestTag.IsValid())
	{
		SetTrackedInternal(Quest->QuestTag);
	}

	ApplyTransition(Index, Quest->StartTransition);
	return true;
}

void UQuestManagerComponent::ApplyTransition(int32 InstanceIndex, const FQuestTransition& Transition)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex) || QuestInstances.Items[InstanceIndex].Status != EQuestStatus::Active)
	{
		return;
	}

	if (++TransitionCount > QuestManagerPrivate::MaxTransitionsPerOperation)
	{
		UE_LOG(LogQuestSystem, Error, TEXT("Quest %s: more than %d step transitions in one update. The graph loops without waiting for the player (steps without objectives, or skip tags, pointing at each other). Quest failed."),
			*QuestInstances.Items[InstanceIndex].QuestTag.ToString(), QuestManagerPrivate::MaxTransitionsPerOperation);
		FinishQuestInternal(InstanceIndex, EQuestStatus::Failed);
		return;
	}

	switch (Transition.Type)
	{
	case EQuestTransitionType::None:
		return;

	case EQuestTransitionType::CompleteQuest:
		FinishQuestInternal(InstanceIndex, EQuestStatus::Completed);
		return;

	case EQuestTransitionType::FailQuest:
		FinishQuestInternal(InstanceIndex, EQuestStatus::Failed);
		return;

	case EQuestTransitionType::GoToStep:
	{
		const UQuestDefinition* Definition = QuestInstances.Items[InstanceIndex].Definition;
		const int32 Target = Definition ? Definition->ResolveTransitionTarget(Transition) : INDEX_NONE;
		if (Target == INDEX_NONE)
		{
			UE_LOG(LogQuestSystem, Error, TEXT("Quest %s: a transition points to a step that does not exist. Re-save the quest in the quest graph editor. Completing the quest."),
				*QuestInstances.Items[InstanceIndex].QuestTag.ToString());
			FinishQuestInternal(InstanceIndex, EQuestStatus::Completed);
			return;
		}
		EnterStep(InstanceIndex, Target);
		return;
	}
	}
}

void UQuestManagerComponent::EnterStep(int32 InstanceIndex, int32 StepIndex)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	const UQuestDefinition* Definition = QuestInstances.Items[InstanceIndex].Definition;
	const FGameplayTag QuestTag = QuestInstances.Items[InstanceIndex].QuestTag;
	const FQuestStep* Step = Definition ? Definition->GetStep(StepIndex) : nullptr;
	if (!Step || QuestInstances.Items[InstanceIndex].Status != EQuestStatus::Active)
	{
		return;
	}

	if (GrantedTags.HasAnyExact(Step->SkipIfHasAnyTags))
	{
		if (IsVerbose())
		{
			UE_LOG(LogQuestSystem, Log, TEXT("Quest %s: skipping step '%s'."), *QuestTag.ToString(), *Step->Title.ToString());
		}

		// A skipped step behaves as if it was entered and succeeded at once.
		GrantTagsInternal(Step->TagsToGrantOnEnter);
		RemoveTagsInternal(Step->TagsToRemoveOnEnter);
		GrantTagsInternal(Step->TagsToGrantOnSuccess);
		RemoveTagsInternal(Step->TagsToRemoveOnSuccess);
		ApplyTransition(InstanceIndex, Step->SuccessTransition);
		return;
	}

	{
		FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
		Instance.StepIndex = StepIndex;
		Instance.Objectives.Reset();
		Instance.Objectives.SetNum(Step->Objectives.Num());
		Instance.BranchStates.Reset();
		Instance.BranchStates.SetNum(Step->Branches.Num());
		QuestInstances.MarkItemDirty(Instance);
	}

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Quest %s: entered step %d '%s' (%s)."), *QuestTag.ToString(), StepIndex, *Step->Title.ToString(), *QuestManagerPrivate::TagToString(Step->StepTag));
	}

	Notify(FQuestPendingNotification::EType::StepChanged, QuestTag, Step->StepTag, StepIndex);
	GrantTagsInternal(Step->TagsToGrantOnEnter);
	RemoveTagsInternal(Step->TagsToRemoveOnEnter);

	EvaluateStep(InstanceIndex);
}

bool UQuestManagerComponent::ApplyEventToQuest(int32 InstanceIndex, const FQuestEvent& Event)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return false;
	}

	bool bChanged = false;
	int32 BranchToTake = INDEX_NONE;
	{
		FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
		const FQuestStep* Step = Instance.GetCurrentStep();
		if (Instance.Status != EQuestStatus::Active || !Step)
		{
			return false;
		}

		// 1. Branches first: if one event both progresses and fails the step, the failure wins.
		for (int32 BranchIndex = 0; BranchIndex < Step->Branches.Num(); ++BranchIndex)
		{
			const FQuestObjective* Condition = Step->Branches[BranchIndex].GetCondition();
			if (!Condition || !Instance.BranchStates.IsValidIndex(BranchIndex) || Instance.BranchStates[BranchIndex].bCompleted || !Condition->MatchesEvent(Event))
			{
				continue;
			}

			FQuestObjectiveState NewState = Instance.BranchStates[BranchIndex];
			if (Condition->HandleEvent(Event, NewState) && NewState != Instance.BranchStates[BranchIndex])
			{
				Instance.BranchStates[BranchIndex] = NewState;
				QuestInstances.MarkItemDirty(Instance);
				bChanged = true;

				if (NewState.bCompleted)
				{
					BranchToTake = BranchIndex;
					break;
				}
			}
		}

		// 2. Objectives. Sequential index computed once so one event cannot complete two sequential objectives.
		if (BranchToTake == INDEX_NONE)
		{
			const int32 SequentialIndex = GetSequentialActiveIndex(Instance);

			for (int32 ObjectiveIndex = 0; ObjectiveIndex < Step->Objectives.Num(); ++ObjectiveIndex)
			{
				const FQuestObjective* Objective = Step->GetObjective(ObjectiveIndex);
				if (!Objective || !IsObjectiveAcceptingInput(Instance, ObjectiveIndex, SequentialIndex) || !Objective->MatchesEvent(Event))
				{
					continue;
				}

				FQuestObjectiveState NewState = Instance.Objectives[ObjectiveIndex];
				if (Objective->HandleEvent(Event, NewState) && NewState != Instance.Objectives[ObjectiveIndex])
				{
					SetObjectiveState(Instance, ObjectiveIndex, NewState);
					bChanged = true;
				}
			}
		}
	}

	if (BranchToTake != INDEX_NONE)
	{
		TakeBranch(InstanceIndex, BranchToTake);
	}
	else if (bChanged)
	{
		TryCompleteStep(InstanceIndex);
	}
	return bChanged;
}

void UQuestManagerComponent::EvaluateStep(int32 InstanceIndex)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	int32 BranchToTake = INDEX_NONE;
	{
		FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
		const FQuestStep* Step = Instance.GetCurrentStep();
		if (Instance.Status != EQuestStatus::Active || !Step)
		{
			return;
		}

		for (int32 BranchIndex = 0; BranchIndex < Step->Branches.Num(); ++BranchIndex)
		{
			const FQuestObjective* Condition = Step->Branches[BranchIndex].GetCondition();
			if (!Condition || !Instance.BranchStates.IsValidIndex(BranchIndex) || Instance.BranchStates[BranchIndex].bCompleted)
			{
				continue;
			}

			FQuestObjectiveState NewState = Instance.BranchStates[BranchIndex];
			if (Condition->EvaluateState(*this, NewState) && NewState != Instance.BranchStates[BranchIndex])
			{
				Instance.BranchStates[BranchIndex] = NewState;
				QuestInstances.MarkItemDirty(Instance);

				if (NewState.bCompleted)
				{
					BranchToTake = BranchIndex;
					break;
				}
			}
		}

		if (BranchToTake == INDEX_NONE)
		{
			const int32 SequentialIndex = GetSequentialActiveIndex(Instance);
			for (int32 ObjectiveIndex = 0; ObjectiveIndex < Step->Objectives.Num(); ++ObjectiveIndex)
			{
				const FQuestObjective* Objective = Step->GetObjective(ObjectiveIndex);
				if (!Objective || !IsObjectiveAcceptingInput(Instance, ObjectiveIndex, SequentialIndex))
				{
					continue;
				}

				FQuestObjectiveState NewState = Instance.Objectives[ObjectiveIndex];
				if (Objective->EvaluateState(*this, NewState) && NewState != Instance.Objectives[ObjectiveIndex])
				{
					SetObjectiveState(Instance, ObjectiveIndex, NewState);
				}
			}
		}
	}

	if (BranchToTake != INDEX_NONE)
	{
		TakeBranch(InstanceIndex, BranchToTake);
	}
	else
	{
		TryCompleteStep(InstanceIndex);
	}
}

void UQuestManagerComponent::TryCompleteStep(int32 InstanceIndex)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	const FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
	if (Instance.Status == EQuestStatus::Active && IsStepComplete(Instance))
	{
		CompleteStep(InstanceIndex);
	}
}

void UQuestManagerComponent::CompleteStep(int32 InstanceIndex)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	const FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
	const FQuestStep* Step = Instance.GetCurrentStep();
	if (Instance.Status != EQuestStatus::Active || !Step)
	{
		return;
	}

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Quest %s: step '%s' succeeded."), *Instance.QuestTag.ToString(), *Step->Title.ToString());
	}

	if (Step->bAutoSave)
	{
		Notify(FQuestPendingNotification::EType::SaveRequested, Instance.QuestTag, Step->StepTag);
	}

	// Step points into the definition asset, so it stays valid while the instance changes below.
	GrantTagsInternal(Step->TagsToGrantOnSuccess);
	RemoveTagsInternal(Step->TagsToRemoveOnSuccess);
	ApplyTransition(InstanceIndex, Step->SuccessTransition);
}

void UQuestManagerComponent::TakeBranch(int32 InstanceIndex, int32 BranchIndex)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	const FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
	const FQuestStep* Step = Instance.GetCurrentStep();
	if (Instance.Status != EQuestStatus::Active || !Step || !Step->Branches.IsValidIndex(BranchIndex))
	{
		return;
	}

	const FQuestBranch& Branch = Step->Branches[BranchIndex];
	UE_LOG(LogQuestSystem, Log, TEXT("Quest %s: step '%s' left through branch '%s'."), *Instance.QuestTag.ToString(), *Step->Title.ToString(), *Branch.Label.ToString());

	Notify(FQuestPendingNotification::EType::BranchTaken, Instance.QuestTag, Step->StepTag, BranchIndex, 0, Branch.Label);
	if (Step->bAutoSave)
	{
		Notify(FQuestPendingNotification::EType::SaveRequested, Instance.QuestTag, Step->StepTag);
	}
	GrantTagsInternal(Branch.TagsToGrant);
	RemoveTagsInternal(Branch.TagsToRemove);
	ApplyTransition(InstanceIndex, Branch.Transition);
}

void UQuestManagerComponent::FinishQuestInternal(int32 InstanceIndex, EQuestStatus FinalStatus)
{
	if (!QuestInstances.Items.IsValidIndex(InstanceIndex))
	{
		return;
	}

	FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
	if (Instance.Status != EQuestStatus::Active)
	{
		return;
	}

	Instance.Status = FinalStatus;
	QuestInstances.MarkItemDirty(Instance);

	const FGameplayTag QuestTag = Instance.QuestTag;
	const UQuestDefinition* Definition = Instance.Definition;

	UE_LOG(LogQuestSystem, Log, TEXT("Quest %s %s."), *QuestTag.ToString(), *QuestManagerPrivate::StatusToString(FinalStatus));

	switch (FinalStatus)
	{
	case EQuestStatus::Completed:
		if (Definition)
		{
			GrantTagsInternal(Definition->TagsToGrantOnComplete);
			if (Definition->bGrantQuestTagOnComplete)
			{
				GrantTagInternal(QuestTag);
			}
		}
		Notify(FQuestPendingNotification::EType::Completed, QuestTag);
		break;

	case EQuestStatus::Failed:
		if (Definition)
		{
			GrantTagsInternal(Definition->TagsToGrantOnFail);
		}
		Notify(FQuestPendingNotification::EType::Failed, QuestTag);
		break;

	case EQuestStatus::Abandoned:
		Notify(FQuestPendingNotification::EType::Abandoned, QuestTag);
		break;

	default:
		break;
	}

	if (TrackedQuestTag == QuestTag)
	{
		// Hand tracking over to another auto-tracked active quest, if any.
		FGameplayTag NextTracked;
		for (const FQuestInstance& Other : QuestInstances.Items)
		{
			if (Other.Status == EQuestStatus::Active && Other.Definition && Other.Definition->bAutoTrack)
			{
				NextTracked = Other.QuestTag;
				break;
			}
		}
		SetTrackedInternal(NextTracked);
	}
}


bool UQuestManagerComponent::IsStepComplete(const FQuestInstance& Instance) const
{
	const FQuestStep* Step = Instance.GetCurrentStep();
	if (!Step)
	{
		return false;
	}

	// No objectives: wait for a branch, or pass straight through when there is none.
	if (Step->Objectives.IsEmpty())
	{
		return Step->Branches.IsEmpty();
	}

	bool bHasRequired = false;
	for (int32 Index = 0; Index < Step->Objectives.Num(); ++Index)
	{
		const FQuestObjective* Objective = Step->GetObjective(Index);
		if (Objective && !Objective->bOptional)
		{
			bHasRequired = true;
			break;
		}
	}

	// With no required objectives, optional ones count as required (otherwise the step would end instantly).
	int32 Considered = 0;
	int32 Completed = 0;
	for (int32 Index = 0; Index < Step->Objectives.Num(); ++Index)
	{
		const FQuestObjective* Objective = Step->GetObjective(Index);
		if (!Objective || (bHasRequired && Objective->bOptional))
		{
			continue;
		}

		++Considered;
		if (Instance.Objectives.IsValidIndex(Index) && Instance.Objectives[Index].bCompleted)
		{
			++Completed;
		}
	}

	if (Considered == 0)
	{
		return Step->Branches.IsEmpty();
	}

	return Step->CompletionMode == EQuestStepCompletionMode::AllRequired ? Completed == Considered : Completed > 0;
}

int32 UQuestManagerComponent::GetSequentialActiveIndex(const FQuestInstance& Instance) const
{
	const FQuestStep* Step = Instance.GetCurrentStep();
	if (!Step || !Step->bSequentialObjectives)
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index < Step->Objectives.Num(); ++Index)
	{
		const FQuestObjective* Objective = Step->GetObjective(Index);
		if (Objective && !Objective->bOptional && !(Instance.Objectives.IsValidIndex(Index) && Instance.Objectives[Index].bCompleted))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool UQuestManagerComponent::IsObjectiveAcceptingInput(const FQuestInstance& Instance, int32 ObjectiveIndex, int32 SequentialIndex) const
{
	const FQuestStep* Step = Instance.GetCurrentStep();
	const FQuestObjective* Objective = Step ? Step->GetObjective(ObjectiveIndex) : nullptr;
	if (!Objective || !Instance.Objectives.IsValidIndex(ObjectiveIndex))
	{
		return false;
	}

	if (Instance.Objectives[ObjectiveIndex].bCompleted)
	{
		return Objective->CanRegress();
	}

	if (Step->bSequentialObjectives && !Objective->bOptional)
	{
		return ObjectiveIndex == SequentialIndex;
	}

	return true;
}

void UQuestManagerComponent::SetObjectiveState(FQuestInstance& Instance, int32 ObjectiveIndex, const FQuestObjectiveState& NewState)
{
	if (!Instance.Objectives.IsValidIndex(ObjectiveIndex))
	{
		return;
	}

	const FQuestObjectiveState OldState = Instance.Objectives[ObjectiveIndex];
	Instance.Objectives[ObjectiveIndex] = NewState;
	QuestInstances.MarkItemDirty(Instance);

	const FQuestStep* Step = Instance.GetCurrentStep();
	const FQuestObjective* Objective = Step ? Step->GetObjective(ObjectiveIndex) : nullptr;
	const FGameplayTag ObjectiveTag = Objective ? Objective->ObjectiveTag : FGameplayTag();
	const int32 Target = Objective ? Objective->GetTargetCount() : 1;

	Notify(FQuestPendingNotification::EType::ObjectiveProgress, Instance.QuestTag, ObjectiveTag, NewState.CurrentCount, Target);
	if (NewState.bCompleted && !OldState.bCompleted)
	{
		Notify(FQuestPendingNotification::EType::ObjectiveCompleted, Instance.QuestTag, ObjectiveTag);
	}

	if (IsVerbose())
	{
		UE_LOG(LogQuestSystem, Log, TEXT("Quest %s: objective %s %d/%d%s"), *Instance.QuestTag.ToString(), *QuestManagerPrivate::TagToString(ObjectiveTag), NewState.CurrentCount, Target, NewState.bCompleted ? TEXT(" (completed)") : TEXT(""));
	}

	// Sequential steps may have unlocked the next objective, which could already be satisfied passively.
	bEvaluationPending = true;
}

void UQuestManagerComponent::EvaluateAll()
{
	// 1. Quest-wide fail tags, branch conditions and passive objectives of active quests.
	for (const FGameplayTag& QuestTag : GetActiveQuestTagsInternal())
	{
		const int32 Index = FindInstanceIndex(QuestTag);
		if (Index == INDEX_NONE || QuestInstances.Items[Index].Status != EQuestStatus::Active)
		{
			continue;
		}

		const UQuestDefinition* Definition = QuestInstances.Items[Index].Definition;
		if (Definition && GrantedTags.HasAnyExact(Definition->FailIfHasAnyTags))
		{
			FinishQuestInternal(Index, EQuestStatus::Failed);
			continue;
		}

		EvaluateStep(Index);
	}

	// 2. Auto-start quests that were never started and are now available.
	if (const UQuestDatabase* Database = GetDatabase())
	{
		for (const TObjectPtr<UQuestDefinition>& Quest : Database->Quests)
		{
			if (Quest && Quest->bAutoStart && FindInstanceIndex(Quest->QuestTag) == INDEX_NONE && CanStartQuest(Quest))
			{
				StartQuestInternal(Quest);
			}
		}
	}
}

// =====================================================================================================================
// Notifications
// =====================================================================================================================

void UQuestManagerComponent::Notify(FQuestPendingNotification::EType Type, const FGameplayTag& Tag, const FGameplayTag& SubTag, int32 ValueA, int32 ValueB, const FText& Text)
{
	FQuestPendingNotification& Notification = PendingNotifications.AddDefaulted_GetRef();
	Notification.Type = Type;
	Notification.Tag = Tag;
	Notification.SubTag = SubTag;
	Notification.ValueA = ValueA;
	Notification.ValueB = ValueB;
	Notification.Text = Text;
}

void UQuestManagerComponent::OnOutermostScopeEnd()
{
	const AActor* OwnerActor = GetOwner();
	if (OwnerActor && OwnerActor->HasAuthority())
	{
		++ProcessingDepth;

		int32 Pass = 0;
		while (bEvaluationPending && Pass < QuestManagerPrivate::MaxEvaluationPasses)
		{
			bEvaluationPending = false;
			++Pass;
			EvaluateAll();
		}

		if (bEvaluationPending)
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("%s: quest evaluation did not settle after %d passes. Check for quests whose tags keep enabling/failing each other."), *GetPathNameSafe(this), QuestManagerPrivate::MaxEvaluationPasses);
			bEvaluationPending = false;
		}

		--ProcessingDepth;
	}

	TransitionCount = 0;
	BroadcastPendingNotifications();
}

void UQuestManagerComponent::BroadcastPendingNotifications()
{
	if (ProcessingDepth > 0 || PendingNotifications.IsEmpty())
	{
		return;
	}

	using EType = FQuestPendingNotification::EType;

	// Handlers may start new operations; those queue and flush on their own.
	TArray<FQuestPendingNotification> Batch = MoveTemp(PendingNotifications);
	PendingNotifications.Reset();

	TArray<FGameplayTag> UpdatedQuests;
	bool bLoaded = false;
	const FQuestPendingNotification* SaveRequest = nullptr;

	for (const FQuestPendingNotification& Notification : Batch)
	{
		switch (Notification.Type)
		{
		case EType::Started:
			OnQuestStarted.Broadcast(Notification.Tag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::StepChanged:
			OnQuestStepChanged.Broadcast(Notification.Tag, Notification.SubTag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::BranchTaken:
			OnQuestBranchTaken.Broadcast(Notification.Tag, Notification.SubTag, Notification.Text);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::ObjectiveProgress:
			OnObjectiveProgress.Broadcast(Notification.Tag, Notification.SubTag, Notification.ValueA, Notification.ValueB);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::ObjectiveCompleted:
			OnObjectiveCompleted.Broadcast(Notification.Tag, Notification.SubTag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::Completed:
			OnQuestCompleted.Broadcast(Notification.Tag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::Failed:
			OnQuestFailed.Broadcast(Notification.Tag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::Abandoned:
			OnQuestAbandoned.Broadcast(Notification.Tag);
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::Updated:
			UpdatedQuests.AddUnique(Notification.Tag);
			break;
		case EType::TagGranted:
			OnTagGranted.Broadcast(Notification.Tag);
			break;
		case EType::TagRemoved:
			OnTagRemoved.Broadcast(Notification.Tag);
			break;
		case EType::TrackedChanged:
			OnTrackedQuestChanged.Broadcast(Notification.Tag);
			break;
		case EType::Loaded:
			bLoaded = true;
			break;
		case EType::SaveRequested:
			// coalesced: one save per operation, sent last so it sees the final state
			SaveRequest = &Notification;
			break;
		}
	}

	for (const FGameplayTag& QuestTag : UpdatedQuests)
	{
		if (QuestTag.IsValid())
		{
			OnQuestUpdated.Broadcast(QuestTag);
		}
	}

	if (bLoaded)
	{
		OnQuestsLoaded.Broadcast();
	}

	OnQuestDataChanged.Broadcast();

	if (SaveRequest)
	{
		OnSaveRequested.Broadcast(SaveRequest->Tag, SaveRequest->SubTag);
	}
}

void UQuestManagerComponent::ScheduleNotificationFlush()
{
	if (bFlushScheduled)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	bFlushScheduled = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bFlushScheduled = false;
		BroadcastPendingNotifications();
	}));
}

// =====================================================================================================================
// Replication (clients)
// =====================================================================================================================

void UQuestManagerComponent::ResolveDefinition(FQuestInstance& Instance) const
{
	if (!Instance.Definition)
	{
		if (const UQuestDatabase* Database = GetDatabase())
		{
			Instance.Definition = Database->FindQuest(Instance.QuestTag);
		}
	}
}

void UQuestManagerComponent::CacheReplicatedState(FQuestInstance& Instance)
{
	Instance.LastStatus = Instance.Status;
	Instance.LastStepIndex = Instance.StepIndex;
	Instance.LastObjectives = Instance.Objectives;
}

void UQuestManagerComponent::HandleReplicatedAdd(FQuestInstance& Instance)
{
	ResolveDefinition(Instance);

	// Joining a session receives finished quests as adds too; only an active quest counts as "started".
	if (Instance.Status == EQuestStatus::Active)
	{
		Notify(FQuestPendingNotification::EType::Started, Instance.QuestTag);
	}
	Notify(FQuestPendingNotification::EType::Updated, Instance.QuestTag);

	CacheReplicatedState(Instance);
	ScheduleNotificationFlush();
}

void UQuestManagerComponent::HandleReplicatedChange(FQuestInstance& Instance)
{
	using EType = FQuestPendingNotification::EType;

	ResolveDefinition(Instance);

	if (Instance.Status != Instance.LastStatus)
	{
		switch (Instance.Status)
		{
		case EQuestStatus::Active:    Notify(EType::Started, Instance.QuestTag); break;
		case EQuestStatus::Completed: Notify(EType::Completed, Instance.QuestTag); break;
		case EQuestStatus::Failed:    Notify(EType::Failed, Instance.QuestTag); break;
		case EQuestStatus::Abandoned: Notify(EType::Abandoned, Instance.QuestTag); break;
		default: break;
		}
	}

	if (Instance.Status == EQuestStatus::Active)
	{
		const FQuestStep* Step = Instance.GetCurrentStep();

		if (Instance.StepIndex != Instance.LastStepIndex || Instance.Status != Instance.LastStatus)
		{
			Notify(EType::StepChanged, Instance.QuestTag, Step ? Step->StepTag : FGameplayTag(), Instance.StepIndex);
		}
		else
		{
			for (int32 Index = 0; Index < Instance.Objectives.Num(); ++Index)
			{
				const FQuestObjectiveState& NewState = Instance.Objectives[Index];
				const FQuestObjectiveState OldState = Instance.LastObjectives.IsValidIndex(Index) ? Instance.LastObjectives[Index] : FQuestObjectiveState();
				if (NewState == OldState)
				{
					continue;
				}

				const FQuestObjective* Objective = Step ? Step->GetObjective(Index) : nullptr;
				const FGameplayTag ObjectiveTag = Objective ? Objective->ObjectiveTag : FGameplayTag();
				Notify(EType::ObjectiveProgress, Instance.QuestTag, ObjectiveTag, NewState.CurrentCount, Objective ? Objective->GetTargetCount() : 1);
				if (NewState.bCompleted && !OldState.bCompleted)
				{
					Notify(EType::ObjectiveCompleted, Instance.QuestTag, ObjectiveTag);
				}
			}
		}
	}

	Notify(EType::Updated, Instance.QuestTag);
	CacheReplicatedState(Instance);
	ScheduleNotificationFlush();
}


void UQuestManagerComponent::HandleReplicatedRemove(FQuestInstance& Instance)
{
	Notify(FQuestPendingNotification::EType::Updated, Instance.QuestTag);
	ScheduleNotificationFlush();
}

void UQuestManagerComponent::OnRep_GrantedTags(const FGameplayTagContainer& OldTags)
{
	for (const FGameplayTag& Tag : GrantedTags)
	{
		if (!OldTags.HasTagExact(Tag))
		{
			Notify(FQuestPendingNotification::EType::TagGranted, Tag);
		}
	}
	for (const FGameplayTag& Tag : OldTags)
	{
		if (!GrantedTags.HasTagExact(Tag))
		{
			Notify(FQuestPendingNotification::EType::TagRemoved, Tag);
		}
	}
	BroadcastPendingNotifications();
}

void UQuestManagerComponent::OnRep_TrackedQuest(FGameplayTag OldTrackedQuest)
{
	Notify(FQuestPendingNotification::EType::TrackedChanged, TrackedQuestTag);
	Notify(FQuestPendingNotification::EType::Updated, OldTrackedQuest);
	Notify(FQuestPendingNotification::EType::Updated, TrackedQuestTag);
	BroadcastPendingNotifications();
}


// =====================================================================================================================
// Queries
// =====================================================================================================================

bool UQuestManagerComponent::CanStartQuest(const UQuestDefinition* Quest) const
{
	if (!Quest || !Quest->QuestTag.IsValid() || Quest->Steps.IsEmpty())
	{
		return false;
	}

	if (const FQuestInstance* Existing = FindInstance(Quest->QuestTag))
	{
		if (Existing->Status == EQuestStatus::Active)
		{
			return false;
		}
		if (Existing->Status == EQuestStatus::Completed && !Quest->bRepeatable)
		{
			return false;
		}
	}

	return GrantedTags.HasAllExact(Quest->RequiredTags) && !GrantedTags.HasAnyExact(Quest->BlockedTags);
}

EQuestStatus UQuestManagerComponent::GetQuestStatus(FGameplayTag QuestTag) const
{
	const FQuestInstance* Instance = FindInstance(QuestTag);
	return Instance ? Instance->Status : EQuestStatus::Inactive;
}

FGameplayTag UQuestManagerComponent::GetCurrentStepTag(FGameplayTag QuestTag) const
{
	const FQuestInstance* Instance = FindInstance(QuestTag);
	const FQuestStep* Step = (Instance && Instance->Status == EQuestStatus::Active) ? Instance->GetCurrentStep() : nullptr;
	return Step ? Step->StepTag : FGameplayTag();
}

bool UQuestManagerComponent::IsQuestAtStep(FGameplayTag QuestTag, FGameplayTag StepTag) const
{
	return StepTag.IsValid() && GetCurrentStepTag(QuestTag) == StepTag;
}

TArray<FGameplayTag> UQuestManagerComponent::GetQuestTagsWithStatus(EQuestStatus Status) const
{
	TArray<FGameplayTag> Result;
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (Instance.Status == Status)
		{
			Result.Add(Instance.QuestTag);
		}
	}
	return Result;
}

bool UQuestManagerComponent::GetQuestView(FGameplayTag QuestTag, FQuestView& OutView) const
{
	const FQuestInstance* Instance = FindInstance(QuestTag);
	if (!Instance)
	{
		OutView = FQuestView();
		return false;
	}

	BuildView(*Instance, OutView);
	return true;
}

TArray<FQuestView> UQuestManagerComponent::GetQuestViews(EQuestStatus Status) const
{
	TArray<FQuestView> Result;
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (Instance.Status == Status)
		{
			BuildView(Instance, Result.AddDefaulted_GetRef());
		}
	}
	return Result;
}

void UQuestManagerComponent::BuildView(const FQuestInstance& Instance, FQuestView& OutView) const
{
	OutView = FQuestView();
	OutView.QuestTag = Instance.QuestTag;
	OutView.Status = Instance.Status;
	OutView.StepIndex = Instance.StepIndex;
	OutView.bTracked = TrackedQuestTag.IsValid() && TrackedQuestTag == Instance.QuestTag;

	UQuestDefinition* Definition = Instance.Definition;
	if (!Definition)
	{
		return;
	}

	OutView.Definition = Definition;
	OutView.Title = Definition->Title;
	OutView.Description = Definition->Description;

	const FQuestStep* Step = Instance.GetCurrentStep();
	if (!Step)
	{
		return;
	}

	OutView.StepTag = Step->StepTag;
	OutView.StepTitle = Step->Title;
	OutView.StepDescription = Step->Description;

	const int32 SequentialIndex = GetSequentialActiveIndex(Instance);
	for (int32 Index = 0; Index < Step->Objectives.Num(); ++Index)
	{
		const FQuestObjective* Objective = Step->GetObjective(Index);
		if (!Objective)
		{
			continue;
		}

		const FQuestObjectiveState State = Instance.Objectives.IsValidIndex(Index) ? Instance.Objectives[Index] : FQuestObjectiveState();

		FQuestObjectiveView& View = OutView.Objectives.AddDefaulted_GetRef();
		View.ObjectiveTag = Objective->ObjectiveTag;
		View.Description = Objective->Description;
		View.CurrentCount = State.CurrentCount;
		View.TargetCount = Objective->GetTargetCount();
		View.bCompleted = State.bCompleted;
		View.bOptional = Objective->bOptional;
		View.bHidden = Objective->bHidden;
		View.bActive = Instance.Status == EQuestStatus::Active && !State.bCompleted && IsObjectiveAcceptingInput(Instance, Index, SequentialIndex);
	}
}

FGameplayTagContainer UQuestManagerComponent::GetActiveObjectiveTags(bool bTrackedQuestOnly) const
{
	FGameplayTagContainer Result;
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (Instance.Status != EQuestStatus::Active || (bTrackedQuestOnly && Instance.QuestTag != TrackedQuestTag))
		{
			continue;
		}

		const FQuestStep* Step = Instance.GetCurrentStep();
		if (!Step)
		{
			continue;
		}

		const int32 SequentialIndex = GetSequentialActiveIndex(Instance);
		for (int32 Index = 0; Index < Step->Objectives.Num(); ++Index)
		{
			const FQuestObjective* Objective = Step->GetObjective(Index);
			if (Objective && Objective->ObjectiveTag.IsValid() && Instance.Objectives.IsValidIndex(Index)
				&& !Instance.Objectives[Index].bCompleted && IsObjectiveAcceptingInput(Instance, Index, SequentialIndex))
			{
				Result.AddTag(Objective->ObjectiveTag);
			}
		}
	}
	return Result;
}

FGameplayTagContainer UQuestManagerComponent::GetActiveStepTags(bool bTrackedQuestOnly) const
{
	FGameplayTagContainer Result;
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (Instance.Status != EQuestStatus::Active || (bTrackedQuestOnly && Instance.QuestTag != TrackedQuestTag))
		{
			continue;
		}

		const FQuestStep* Step = Instance.GetCurrentStep();
		if (Step && Step->StepTag.IsValid())
		{
			Result.AddTag(Step->StepTag);
		}
	}
	return Result;
}

bool UQuestManagerComponent::IsObjectiveActive(FGameplayTag ObjectiveTag, bool bTrackedQuestOnly) const
{
	return ObjectiveTag.IsValid() && GetActiveObjectiveTags(bTrackedQuestOnly).HasTagExact(ObjectiveTag);
}

// =====================================================================================================================
// Save / load
// =====================================================================================================================

FQuestSaveData UQuestManagerComponent::ExportSaveData() const
{
	FQuestSaveData Data;
	Data.GrantedTags = GrantedTags;
	Data.TrackedQuest = TrackedQuestTag;

	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		if (!Instance.QuestTag.IsValid() || Instance.Status == EQuestStatus::Inactive)
		{
			continue;
		}

		FQuestSaveEntry& Entry = Data.Quests.AddDefaulted_GetRef();
		Entry.QuestTag = Instance.QuestTag;
		Entry.Status = Instance.Status;

		const FQuestStep* Step = Instance.GetCurrentStep();
		if (Step)
		{
			Entry.StepId = Step->StepId;
		}

		for (int32 Index = 0; Index < Instance.Objectives.Num(); ++Index)
		{
			FQuestObjectiveSaveData& Saved = Entry.Objectives.AddDefaulted_GetRef();
			Saved.Index = Index;
			Saved.State = Instance.Objectives[Index];
			if (const FQuestObjective* Objective = Step ? Step->GetObjective(Index) : nullptr)
			{
				Saved.ObjectiveTag = Objective->ObjectiveTag;
			}
		}

		for (int32 Index = 0; Index < Instance.BranchStates.Num(); ++Index)
		{
			FQuestObjectiveSaveData& Saved = Entry.Branches.AddDefaulted_GetRef();
			Saved.Index = Index;
			Saved.State = Instance.BranchStates[Index];
			if (Step && Step->Branches.IsValidIndex(Index))
			{
				Saved.Id = Step->Branches[Index].BranchId;
			}
		}
	}

	return Data;
}

void UQuestManagerComponent::ImportSaveData(const FQuestSaveData& Data)
{
	if (!CheckAuthority(TEXT("ImportSaveData")))
	{
		return;
	}

	using EType = FQuestPendingNotification::EType;
	FQuestManagerScope Scope(*this);

	// Quests that disappear still get an Updated event so UI can drop them.
	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		Notify(EType::Updated, Instance.QuestTag);
	}
	QuestInstances.Items.Reset();
	QuestInstances.MarkArrayDirty();

	const FGameplayTagContainer OldTags = GrantedTags;
	GrantedTags = Data.GrantedTags;
	for (const FGameplayTag& Tag : OldTags)
	{
		if (!GrantedTags.HasTagExact(Tag))
		{
			Notify(EType::TagRemoved, Tag);
		}
	}
	for (const FGameplayTag& Tag : GrantedTags)
	{
		if (!OldTags.HasTagExact(Tag))
		{
			Notify(EType::TagGranted, Tag);
		}
	}

	const UQuestDatabase* Database = GetDatabase();
	TArray<int32> QuestsToRestart;

	for (const FQuestSaveEntry& Entry : Data.Quests)
	{
		if (Entry.Status == EQuestStatus::Inactive)
		{
			continue;
		}

		UQuestDefinition* Definition = Database ? Database->FindQuest(Entry.QuestTag) : nullptr;
		if (!Definition || Definition->Steps.IsEmpty())
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("ImportSaveData: quest %s is not in the database (or has no steps) - skipped."), *QuestManagerPrivate::TagToString(Entry.QuestTag));
			continue;
		}

		const int32 InstanceIndex = QuestInstances.Items.AddDefaulted();
		FQuestInstance& Instance = QuestInstances.Items[InstanceIndex];
		Instance.Definition = Definition;
		Instance.QuestTag = Entry.QuestTag;
		Instance.Status = Entry.Status;
		Instance.StepIndex = Definition->FindStepIndex(Entry.StepId);

		if (const FQuestStep* Step = Definition->GetStep(Instance.StepIndex))
		{
			Instance.Objectives.SetNum(Step->Objectives.Num());
			for (const FQuestObjectiveSaveData& Saved : Entry.Objectives)
			{
				// Match by tag so reordering objectives in the asset does not scramble old saves.
				int32 Target = Step->FindObjectiveIndex(Saved.ObjectiveTag);
				if (Target == INDEX_NONE && !Saved.ObjectiveTag.IsValid())
				{
					Target = Saved.Index;
				}
				if (Instance.Objectives.IsValidIndex(Target))
				{
					Instance.Objectives[Target] = Saved.State;
				}
			}

			Instance.BranchStates.SetNum(Step->Branches.Num());
			for (const FQuestObjectiveSaveData& Saved : Entry.Branches)
			{
				int32 Target = Step->FindBranchIndex(Saved.Id);
				if (Target == INDEX_NONE && !Saved.Id.IsValid())
				{
					Target = Saved.Index;
				}
				if (Instance.BranchStates.IsValidIndex(Target))
				{
					Instance.BranchStates[Target] = Saved.State;
				}
			}
		}
		else if (Instance.Status == EQuestStatus::Active)
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("ImportSaveData: saved step of quest %s no longer exists - restarting the quest from Start."), *Entry.QuestTag.ToString());
			QuestsToRestart.Add(InstanceIndex);
		}

		QuestInstances.MarkItemDirty(Instance);
		Notify(EType::Updated, Entry.QuestTag);
	}

	// Done after the loop: ApplyTransition never adds items, but keep the import loop simple.
	for (const int32 InstanceIndex : QuestsToRestart)
	{
		if (const UQuestDefinition* Definition = QuestInstances.Items[InstanceIndex].Definition)
		{
			ApplyTransition(InstanceIndex, Definition->StartTransition);
		}
	}

	// Mode / session flags are not part of the save; keep them.
	GrantTagsInternal(InitialGrantedTags);

	const FGameplayTag NewTracked = (Data.TrackedQuest.IsValid() && IsQuestActive(Data.TrackedQuest)) ? Data.TrackedQuest : FGameplayTag();
	SetTrackedInternal(NewTracked);

	Notify(EType::Loaded, FGameplayTag());
	UE_LOG(LogQuestSystem, Log, TEXT("Quest state loaded: %d quests, %d granted tags."), QuestInstances.Items.Num(), GrantedTags.Num());

	// Requirements, branch conditions and passive objectives may be satisfied by the loaded tags.
	bEvaluationPending = true;
}

void UQuestManagerComponent::SerializeQuestState(FArchive& Ar)
{
	FQuestSaveData Data;
	if (Ar.IsSaving())
	{
		Data = ExportSaveData();
	}

	Ar << Data;

	if (Ar.IsLoading() && !Ar.IsError())
	{
		ImportSaveData(Data);
	}
}

// =====================================================================================================================
// Debug
// =====================================================================================================================

FString UQuestManagerComponent::GetDebugString() const
{
	FString Result = FString::Printf(TEXT("QuestManager %s\n  Tracked: %s\n  Granted tags: %s\n"),
		*GetPathNameSafe(this), *QuestManagerPrivate::TagToString(TrackedQuestTag), *GrantedTags.ToStringSimple());

	for (const FQuestInstance& Instance : QuestInstances.Items)
	{
		const FQuestStep* Step = Instance.GetCurrentStep();
		Result += FString::Printf(TEXT("  [%s] %s  step %d '%s' (%s)\n"),
			*QuestManagerPrivate::StatusToString(Instance.Status), *Instance.QuestTag.ToString(), Instance.StepIndex,
			Step ? *Step->Title.ToString() : TEXT("-"), Step ? *QuestManagerPrivate::TagToString(Step->StepTag) : TEXT("-"));

		for (int32 Index = 0; Index < Instance.Objectives.Num(); ++Index)
		{
			const FQuestObjective* Objective = Step ? Step->GetObjective(Index) : nullptr;
			const FQuestObjectiveState& State = Instance.Objectives[Index];
			Result += FString::Printf(TEXT("      - %s %d/%d%s%s\n"),
				Objective ? *QuestManagerPrivate::TagToString(Objective->ObjectiveTag) : TEXT("?"),
				State.CurrentCount, Objective ? Objective->GetTargetCount() : 1,
				State.bCompleted ? TEXT(" done") : TEXT(""),
				(Objective && Objective->bOptional) ? TEXT(" (optional)") : TEXT(""));
		}

		for (int32 Index = 0; Index < Instance.BranchStates.Num(); ++Index)
		{
			const FQuestBranch* Branch = (Step && Step->Branches.IsValidIndex(Index)) ? &Step->Branches[Index] : nullptr;
			Result += FString::Printf(TEXT("      > branch '%s' %d\n"), Branch ? *Branch->Label.ToString() : TEXT("?"), Instance.BranchStates[Index].CurrentCount);
		}
	}

	return Result;
}

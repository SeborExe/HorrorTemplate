// Quest System plugin

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "QuestSystemTypes.h"

DEFINE_LOG_CATEGORY(LogQuestSystem);

IMPLEMENT_MODULE(FDefaultModuleImpl, QuestSystem)

// =====================================================================================================================
// FQuestSaveData binary serialization
// =====================================================================================================================

namespace QuestSavePrivate
{
	static void SerializeTag(FArchive& Ar, FGameplayTag& Tag)
	{
		FString Name;
		if (Ar.IsSaving() && Tag.IsValid())
		{
			Name = Tag.ToString();
		}

		Ar << Name;

		if (Ar.IsLoading())
		{
			Tag = Name.IsEmpty() ? FGameplayTag() : FGameplayTag::RequestGameplayTag(FName(*Name), false);
			if (!Name.IsEmpty() && !Tag.IsValid())
			{
				UE_LOG(LogQuestSystem, Warning, TEXT("Quest save: gameplay tag '%s' no longer exists - dropped."), *Name);
			}
		}
	}

	static void SerializeTags(FArchive& Ar, FGameplayTagContainer& Tags)
	{
		TArray<FGameplayTag> Array;
		if (Ar.IsSaving())
		{
			Tags.GetGameplayTagArray(Array);
		}

		int32 Num = Array.Num();
		Ar << Num;
		if (Ar.IsLoading())
		{
			if (Num < 0 || Num > 100000)
			{
				Ar.SetError();
				return;
			}
			Array.SetNum(Num);
		}

		for (FGameplayTag& Tag : Array)
		{
			SerializeTag(Ar, Tag);
		}

		if (Ar.IsLoading())
		{
			Tags.Reset();
			for (const FGameplayTag& Tag : Array)
			{
				if (Tag.IsValid())
				{
					Tags.AddTag(Tag);
				}
			}
		}
	}

	template <typename T>
	static bool SerializeArrayNum(FArchive& Ar, TArray<T>& Array)
	{
		int32 Num = Array.Num();
		Ar << Num;
		if (Ar.IsLoading())
		{
			if (Num < 0 || Num > 100000)
			{
				Ar.SetError();
				return false;
			}
			Array.SetNum(Num);
		}
		return true;
	}
}

FArchive& operator<<(FArchive& Ar, FQuestSaveData& Data)
{
	using namespace QuestSavePrivate;

	Ar << Data.Version;
	if (Ar.IsLoading() && (Data.Version < 1 || Data.Version > FQuestSaveData::CurrentVersion))
	{
		UE_LOG(LogQuestSystem, Error, TEXT("Quest save: unsupported version %d."), Data.Version);
		Ar.SetError();
		return Ar;
	}

	if (!SerializeArrayNum(Ar, Data.Quests))
	{
		return Ar;
	}

	for (FQuestSaveEntry& Entry : Data.Quests)
	{
		SerializeTag(Ar, Entry.QuestTag);

		uint8 Status = static_cast<uint8>(Entry.Status);
		Ar << Status;
		if (Ar.IsLoading())
		{
			Entry.Status = Status <= static_cast<uint8>(EQuestStatus::Abandoned) ? static_cast<EQuestStatus>(Status) : EQuestStatus::Inactive;
		}

		Ar << Entry.StepId;

		for (TArray<FQuestObjectiveSaveData>* List : { &Entry.Objectives, &Entry.Branches })
		{
			if (!SerializeArrayNum(Ar, *List))
			{
				return Ar;
			}

			for (FQuestObjectiveSaveData& Saved : *List)
			{
				SerializeTag(Ar, Saved.ObjectiveTag);
				Ar << Saved.Id;
				Ar << Saved.Index;
				Ar << Saved.State.CurrentCount;
				Ar << Saved.State.bCompleted;
			}
		}
	}

	SerializeTags(Ar, Data.GrantedTags);
	SerializeTag(Ar, Data.TrackedQuest);

	return Ar;
}

// =====================================================================================================================
// Console commands (not in shipping)
// =====================================================================================================================

#if !UE_BUILD_SHIPPING
namespace QuestConsolePrivate
{
	static UQuestManagerComponent* GetManager(UWorld* World)
	{
		UQuestManagerComponent* Manager = World ? UQuestFunctionLibrary::GetQuestManager(World) : nullptr;
		if (!Manager)
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("No quest manager found in this world."));
		}
		return Manager;
	}

	static FGameplayTag ArgTag(const TArray<FString>& Args, int32 Index)
	{
		if (!Args.IsValidIndex(Index))
		{
			return FGameplayTag();
		}
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*Args[Index]), false);
		if (!Tag.IsValid())
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("Unknown gameplay tag '%s'."), *Args[Index]);
		}
		return Tag;
	}

	using FManagerCommand = TFunction<void(UQuestManagerComponent&, const TArray<FString>&)>;

	static FConsoleCommandWithWorldAndArgsDelegate Make(FManagerCommand Command)
	{
		return FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([Command](const TArray<FString>& Args, UWorld* World)
		{
			if (UQuestManagerComponent* Manager = GetManager(World))
			{
				Command(*Manager, Args);
			}
		});
	}

	static FAutoConsoleCommandWithWorldAndArgs StartCommand(
		TEXT("Quest.Start"),
		TEXT("Quest.Start <QuestTag> - starts a quest, ignoring requirements."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.StartQuestByTag(ArgTag(Args, 0), true);
		}));

	static FAutoConsoleCommandWithWorldAndArgs EventCommand(
		TEXT("Quest.Event"),
		TEXT("Quest.Event <EventTag> [Amount] [ContextTag ...] - reports a quest event."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			FQuestEvent Event(ArgTag(Args, 0));
			if (Args.IsValidIndex(1))
			{
				Event.Amount = FCString::Atoi(*Args[1]);
			}
			for (int32 Index = 2; Index < Args.Num(); ++Index)
			{
				const FGameplayTag Context = ArgTag(Args, Index);
				if (Context.IsValid())
				{
					Event.ContextTags.AddTag(Context);
				}
			}
			Manager.ReportEventStruct(Event);
		}));

	static FAutoConsoleCommandWithWorldAndArgs CompleteStepCommand(
		TEXT("Quest.CompleteStep"),
		TEXT("Quest.CompleteStep <QuestTag> - leaves the current step through its Success pin."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.CompleteCurrentStep(ArgTag(Args, 0));
		}));

	static FAutoConsoleCommandWithWorldAndArgs SetStepCommand(
		TEXT("Quest.SetStep"),
		TEXT("Quest.SetStep <QuestTag> <StepTag | StepIndex> - jumps to a step."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			if (!Args.IsValidIndex(1))
			{
				return;
			}
			if (Args[1].IsNumeric())
			{
				Manager.SetQuestStepByIndex(ArgTag(Args, 0), FCString::Atoi(*Args[1]));
			}
			else
			{
				Manager.SetQuestStep(ArgTag(Args, 0), ArgTag(Args, 1));
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CompleteCommand(
		TEXT("Quest.Complete"),
		TEXT("Quest.Complete <QuestTag> - completes an active quest."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.CompleteQuest(ArgTag(Args, 0));
		}));

	static FAutoConsoleCommandWithWorldAndArgs FailCommand(
		TEXT("Quest.Fail"),
		TEXT("Quest.Fail <QuestTag> - fails an active quest."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.FailQuest(ArgTag(Args, 0));
		}));

	static FAutoConsoleCommandWithWorldAndArgs ResetCommand(
		TEXT("Quest.Reset"),
		TEXT("Quest.Reset <QuestTag> - forgets a quest (and removes its granted quest tag)."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.ResetQuest(ArgTag(Args, 0), true);
		}));

	static FAutoConsoleCommandWithWorldAndArgs GrantCommand(
		TEXT("Quest.GrantTag"),
		TEXT("Quest.GrantTag <Tag> - grants a tag."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.GrantTag(ArgTag(Args, 0));
		}));

	static FAutoConsoleCommandWithWorldAndArgs RemoveCommand(
		TEXT("Quest.RemoveTag"),
		TEXT("Quest.RemoveTag <Tag> - removes a granted tag."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			Manager.RemoveTag(ArgTag(Args, 0));
		}));

	static FAutoConsoleCommandWithWorldAndArgs DumpCommand(
		TEXT("Quest.Dump"),
		TEXT("Quest.Dump - prints every quest, objective and granted tag to the log."),
		Make([](UQuestManagerComponent& Manager, const TArray<FString>& Args)
		{
			TArray<FString> Lines;
			Manager.GetDebugString().ParseIntoArrayLines(Lines);
			for (const FString& Line : Lines)
			{
				UE_LOG(LogQuestSystem, Display, TEXT("%s"), *Line);
			}
		}));
}
#endif

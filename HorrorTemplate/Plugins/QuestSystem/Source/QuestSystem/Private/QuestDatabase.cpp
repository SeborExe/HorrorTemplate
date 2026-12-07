// Quest System plugin

#include "QuestDatabase.h"

#include "QuestDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "QuestDatabase"

UQuestDefinition* UQuestDatabase::FindQuest(FGameplayTag QuestTag) const
{
	if (!QuestTag.IsValid())
	{
		return nullptr;
	}

	for (const TObjectPtr<UQuestDefinition>& Quest : Quests)
	{
		if (Quest && Quest->QuestTag == QuestTag)
		{
			return Quest;
		}
	}
	return nullptr;
}

#if WITH_EDITOR
EDataValidationResult UQuestDatabase::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<FGameplayTag> Seen;

	for (int32 Index = 0; Index < Quests.Num(); ++Index)
	{
		const UQuestDefinition* Quest = Quests[Index];
		if (!Quest)
		{
			Context.AddWarning(FText::Format(LOCTEXT("NullEntry", "Entry {0} is empty."), Index));
			continue;
		}

		bool bAlreadySeen = false;
		Seen.Add(Quest->QuestTag, &bAlreadySeen);
		if (bAlreadySeen)
		{
			Context.AddError(FText::Format(LOCTEXT("Duplicate", "QuestTag {0} is used by more than one quest ({1})."), FText::FromString(Quest->QuestTag.ToString()), FText::FromString(Quest->GetName())));
			Result = EDataValidationResult::Invalid;
		}
	}

	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE

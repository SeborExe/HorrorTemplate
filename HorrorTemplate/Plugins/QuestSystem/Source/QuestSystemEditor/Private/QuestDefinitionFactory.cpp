// Quest System plugin - editor

#include "QuestDefinitionFactory.h"

#include "QuestDefinition.h"
#include "QuestGraphCompiler.h"

#define LOCTEXT_NAMESPACE "QuestDefinitionFactory"

UQuestDefinitionFactory::UQuestDefinitionFactory()
{
	SupportedClass = UQuestDefinition::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UQuestDefinitionFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	UQuestDefinition* Quest = NewObject<UQuestDefinition>(InParent, InClass, InName, Flags | RF_Transactional);
	FQuestGraphCompiler::GetOrCreateGraph(Quest);
	return Quest;
}

FText UQuestDefinitionFactory::GetDisplayName() const
{
	return LOCTEXT("DisplayName", "Quest");
}

#undef LOCTEXT_NAMESPACE

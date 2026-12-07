// Quest System plugin - editor

#include "AssetDefinition_QuestDefinition.h"

#include "QuestDefinition.h"
#include "QuestDefinitionEditor.h"

#define LOCTEXT_NAMESPACE "AssetDefinition_QuestDefinition"

FText UAssetDefinition_QuestDefinition::GetAssetDisplayName() const
{
	return LOCTEXT("DisplayName", "Quest");
}

FLinearColor UAssetDefinition_QuestDefinition::GetAssetColor() const
{
	return FLinearColor(0.9f, 0.6f, 0.1f);
}

TSoftClassPtr<UObject> UAssetDefinition_QuestDefinition::GetAssetClass() const
{
	return UQuestDefinition::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_QuestDefinition::GetAssetCategories() const
{
	static const auto Categories = { EAssetCategoryPaths::Gameplay };
	return Categories;
}

EAssetCommandResult UAssetDefinition_QuestDefinition::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	for (UQuestDefinition* Quest : OpenArgs.LoadObjects<UQuestDefinition>())
	{
		const TSharedRef<FQuestDefinitionEditor> Editor = MakeShared<FQuestDefinitionEditor>();
		Editor->InitQuestEditor(OpenArgs.GetToolkitMode(), OpenArgs.ToolkitHost, Quest);
	}
	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE

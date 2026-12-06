#include "AssetDefinition_DialogueAsset.h"

#include "Dialogue/DialogueAsset.h"
#include "DialogueAssetEditor.h"

#define LOCTEXT_NAMESPACE "AssetDefinition_DialogueAsset"

FText UAssetDefinition_DialogueAsset::GetAssetDisplayName() const
{
	return LOCTEXT("DisplayName", "Dialogue");
}

FLinearColor UAssetDefinition_DialogueAsset::GetAssetColor() const
{
	return FLinearColor(0.2f, 0.55f, 1.f);
}

TSoftClassPtr<UObject> UAssetDefinition_DialogueAsset::GetAssetClass() const
{
	return UDialogueAsset::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_DialogueAsset::GetAssetCategories() const
{
	static const auto Categories = { EAssetCategoryPaths::Misc };
	return Categories;
}

EAssetCommandResult UAssetDefinition_DialogueAsset::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	for (UDialogueAsset* Asset : OpenArgs.LoadObjects<UDialogueAsset>())
	{
		const TSharedRef<FDialogueAssetEditor> Editor = MakeShared<FDialogueAssetEditor>();
		Editor->InitDialogueEditor(OpenArgs.GetToolkitMode(), OpenArgs.ToolkitHost, Asset);
	}
	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE

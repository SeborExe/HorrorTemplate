#include "DialogueAssetFactory.h"

#include "Dialogue/DialogueAsset.h"

#define LOCTEXT_NAMESPACE "DialogueAssetFactory"

UDialogueAssetFactory::UDialogueAssetFactory()
{
	SupportedClass = UDialogueAsset::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UDialogueAssetFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	// Graf powstaje przy pierwszym otwarciu edytora
	return NewObject<UDialogueAsset>(InParent, InClass, InName, Flags);
}

FText UDialogueAssetFactory::GetDisplayName() const
{
	return LOCTEXT("DisplayName", "Dialogue");
}

#undef LOCTEXT_NAMESPACE

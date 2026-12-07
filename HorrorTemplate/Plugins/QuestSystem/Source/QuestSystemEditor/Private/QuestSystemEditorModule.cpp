// Quest System plugin - editor

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "QuestDefinition.h"
#include "QuestGraphCompiler.h"
#include "QuestSystemTypes.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/UObjectGlobals.h"

class FQuestSystemEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		PreSaveHandle = FCoreUObjectDelegates::OnObjectPreSave.AddRaw(this, &FQuestSystemEditorModule::HandleObjectPreSave);
	}

	virtual void ShutdownModule() override
	{
		FCoreUObjectDelegates::OnObjectPreSave.Remove(PreSaveHandle);
	}

private:
	/** Quests edited without opening the graph editor (or changed by scripts) still get fresh runtime data on save. */
	void HandleObjectPreSave(UObject* Object, FObjectPreSaveContext SaveContext)
	{
		UQuestDefinition* Quest = Cast<UQuestDefinition>(Object);
		if (!Quest || !Quest->EdGraph)
		{
			return;
		}

		const FQuestGraphCompileResult Result = FQuestGraphCompiler::Compile(Quest);
		for (const FText& Error : Result.Errors)
		{
			UE_LOG(LogQuestSystem, Error, TEXT("%s: %s"), *Quest->GetName(), *Error.ToString());
		}
		for (const FText& Warning : Result.Warnings)
		{
			UE_LOG(LogQuestSystem, Warning, TEXT("%s: %s"), *Quest->GetName(), *Warning.ToString());
		}
	}

	FDelegateHandle PreSaveHandle;
};

IMPLEMENT_MODULE(FQuestSystemEditorModule, QuestSystemEditor)

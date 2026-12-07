// Quest System plugin - editor

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "GraphEditor.h"
#include "Misc/NotifyHook.h"
#include "Toolkits/AssetEditorToolkit.h"

class IDetailsView;
class SDockTab;
class UQuestDefinition;
struct FEdGraphEditAction;

/** Asset editor for UQuestDefinition: node graph on the left, details of the selected node (or the quest) on the right. */
class FQuestDefinitionEditor : public FAssetEditorToolkit, public FNotifyHook, public FSelfRegisteringEditorUndoClient
{
public:
	virtual ~FQuestDefinitionEditor() override;

	void InitQuestEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UQuestDefinition* Quest);

	// FAssetEditorToolkit
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FString GetWorldCentricTabPrefix() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;
	virtual void SaveAsset_Execute() override;

	// FNotifyHook
	using FNotifyHook::NotifyPostChange;
	virtual void NotifyPostChange(const FPropertyChangedEvent& PropertyChangedEvent, FProperty* PropertyThatChanged) override;

	// FEditorUndoClient
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override { PostUndo(bSuccess); }

private:
	TSharedRef<SDockTab> SpawnGraphTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnDetailsTab(const FSpawnTabArgs& Args);

	void CreateWidgets();
	void BindGraphCommands();

	void OnSelectionChanged(const FGraphPanelSelectionSet& Selection);
	void OnGraphChanged(const FEdGraphEditAction& Action);

	void DeleteSelectedNodes();
	bool CanDeleteSelectedNodes() const;
	void SelectAllNodes();

	/** Writes the graph into the runtime data and refreshes the status line. */
	void Compile();

	FText GetStatusText() const { return StatusText; }
	FSlateColor GetStatusColor() const;

	TWeakObjectPtr<UQuestDefinition> QuestAsset;
	TSharedPtr<SGraphEditor> GraphEditor;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<FUICommandList> GraphCommands;
	FDelegateHandle GraphChangedHandle;

	FText StatusText;
	bool bHasErrors = false;
	bool bHasWarnings = false;
	bool bCompiling = false;
};

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "GraphEditor.h"
#include "Misc/NotifyHook.h"
#include "TickableEditorObject.h"
#include "Toolkits/AssetEditorToolkit.h"

class IDetailsView;
class SDockTab;
class UDialogueAsset;
class UDialogueGraph;

/**
 * Edytor assetu dialogu: zakladka Graph + zakladka Details.
 * Kazda zmiana w grafie oznacza asset do przekompilowania; kompilacja dzieje sie
 * w nastepnej klatce (Tick), wiec Nodes / StartingNodes sa zawsze aktualne.
 */
class FDialogueAssetEditor
	: public FAssetEditorToolkit
	, public FNotifyHook
	, public FEditorUndoClient
	, public FTickableEditorObject
{
public:
	virtual ~FDialogueAssetEditor() override;

	void InitDialogueEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UDialogueAsset* Asset);

	// FAssetEditorToolkit / IToolkit
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FString GetWorldCentricTabPrefix() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager) override;
	virtual void SaveAsset_Execute() override;
	virtual void SaveAssetAs_Execute() override;

	// FNotifyHook
	virtual void NotifyPostChange(const FPropertyChangedEvent& PropertyChangedEvent, FProperty* PropertyThatChanged) override;

	// FEditorUndoClient
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override;

	// FTickableEditorObject
	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Always; }
	virtual TStatId GetStatId() const override;

private:
	TSharedRef<SDockTab> SpawnGraphTab(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnDetailsTab(const FSpawnTabArgs& Args);

	void CreateGraphEditor();
	void BindGraphCommands();

	void OnSelectionChanged(const FGraphPanelSelectionSet& NewSelection);
	void OnObjectModified(UObject* Object);

	void RequestCompile() { bCompilePending = true; }
	void CompileNow();

	// Komendy grafu
	void SelectAllNodes();
	void DeleteSelectedNodes();
	bool CanDeleteNodes() const;
	void CopySelectedNodes();
	bool CanCopyNodes() const;
	void CutSelectedNodes();
	void PasteNodes();
	bool CanPasteNodes() const;
	void DuplicateNodes();

	UDialogueGraph* GetGraph() const;

	TWeakObjectPtr<UDialogueAsset> DialogueAsset;
	TSharedPtr<SGraphEditor> GraphEditor;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<FUICommandList> GraphEditorCommands;
	FDelegateHandle ObjectModifiedHandle;
	bool bCompilePending = false;

	static const FName GraphTabId;
	static const FName DetailsTabId;
};

#include "DialogueAssetEditor.h"

#include "Dialogue/DialogueAsset.h"
#include "DialogueGraph.h"
#include "DialogueGraphCompiler.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraphUtilities.h"
#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "DialogueAssetEditor"

const FName FDialogueAssetEditor::GraphTabId(TEXT("DialogueAssetEditor_Graph"));
const FName FDialogueAssetEditor::DetailsTabId(TEXT("DialogueAssetEditor_Details"));

namespace DialogueAssetEditorPrivate
{
	const FName AppIdentifier(TEXT("DialogueSystemEditorApp"));
}

FDialogueAssetEditor::~FDialogueAssetEditor()
{
	if (bCompilePending)
	{
		CompileNow();
	}

	FCoreUObjectDelegates::OnObjectModified.Remove(ObjectModifiedHandle);

	if (GEditor)
	{
		GEditor->UnregisterForUndo(this);
	}
}

void FDialogueAssetEditor::InitDialogueEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UDialogueAsset* Asset)
{
	DialogueAsset = Asset;

	// Graf (lub migracja ze starych tablic) + swieza kompilacja
	FDialogueGraphCompiler::EnsureGraph(Asset);
	FDialogueGraphCompiler::Compile(Asset);

	if (GEditor)
	{
		GEditor->RegisterForUndo(this);
	}
	ObjectModifiedHandle = FCoreUObjectDelegates::OnObjectModified.AddRaw(this, &FDialogueAssetEditor::OnObjectModified);

	BindGraphCommands();
	CreateGraphEditor();

	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsArgs.NotifyHook = this;
	DetailsView = PropertyModule.CreateDetailView(DetailsArgs);
	DetailsView->SetObject(Asset);

	const TSharedRef<FTabManager::FLayout> Layout = FTabManager::NewLayout(TEXT("Standalone_DialogueSystemEditor_v1"))
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.72f)
				->SetHideTabWell(true)
				->AddTab(GraphTabId, ETabState::OpenedTab)
			)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.28f)
				->AddTab(DetailsTabId, ETabState::OpenedTab)
			)
		);

	InitAssetEditor(Mode, InitToolkitHost, DialogueAssetEditorPrivate::AppIdentifier, Layout,
		/*bCreateDefaultStandaloneMenu*/ true, /*bCreateDefaultToolbar*/ true, Asset);
}

// ---------------------------------------------------------------------------
// Toolkit

FName FDialogueAssetEditor::GetToolkitFName() const
{
	return FName(TEXT("DialogueAssetEditor"));
}

FText FDialogueAssetEditor::GetBaseToolkitName() const
{
	return LOCTEXT("ToolkitName", "Dialogue Editor");
}

FString FDialogueAssetEditor::GetWorldCentricTabPrefix() const
{
	return TEXT("Dialogue ");
}

FLinearColor FDialogueAssetEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.2f, 0.5f, 1.f, 0.5f);
}

void FDialogueAssetEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceMenu", "Dialogue Editor"));
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	InTabManager->RegisterTabSpawner(GraphTabId, FOnSpawnTab::CreateSP(this, &FDialogueAssetEditor::SpawnGraphTab))
		.SetDisplayName(LOCTEXT("GraphTab", "Graph"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());

	InTabManager->RegisterTabSpawner(DetailsTabId, FOnSpawnTab::CreateSP(this, &FDialogueAssetEditor::SpawnDetailsTab))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
}

void FDialogueAssetEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
	InTabManager->UnregisterTabSpawner(GraphTabId);
	InTabManager->UnregisterTabSpawner(DetailsTabId);
}

TSharedRef<SDockTab> FDialogueAssetEditor::SpawnGraphTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("GraphTabLabel", "Graph"))
		[
			GraphEditor.ToSharedRef()
		];
}

TSharedRef<SDockTab> FDialogueAssetEditor::SpawnDetailsTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTabLabel", "Details"))
		[
			DetailsView.ToSharedRef()
		];
}

void FDialogueAssetEditor::SaveAsset_Execute()
{
	CompileNow();
	FAssetEditorToolkit::SaveAsset_Execute();
}

void FDialogueAssetEditor::SaveAssetAs_Execute()
{
	CompileNow();
	FAssetEditorToolkit::SaveAssetAs_Execute();
}

// ---------------------------------------------------------------------------
// Graf

UDialogueGraph* FDialogueAssetEditor::GetGraph() const
{
	const UDialogueAsset* Asset = DialogueAsset.Get();
	return Asset ? Cast<UDialogueGraph>(Asset->EdGraph) : nullptr;
}

void FDialogueAssetEditor::CreateGraphEditor()
{
	FGraphAppearanceInfo Appearance;
	Appearance.CornerText = LOCTEXT("CornerText", "DIALOGUE");

	SGraphEditor::FGraphEditorEvents Events;
	Events.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP(this, &FDialogueAssetEditor::OnSelectionChanged);

	GraphEditor = SNew(SGraphEditor)
		.AdditionalCommands(GraphEditorCommands)
		.IsEditable(true)
		.Appearance(Appearance)
		.GraphToEdit(GetGraph())
		.GraphEvents(Events)
		.AutoExpandActionMenu(true)
		.ShowGraphStateOverlay(false);
}

void FDialogueAssetEditor::BindGraphCommands()
{
	GraphEditorCommands = MakeShared<FUICommandList>();
	const FGenericCommands& Commands = FGenericCommands::Get();

	GraphEditorCommands->MapAction(Commands.SelectAll,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::SelectAllNodes));

	GraphEditorCommands->MapAction(Commands.Delete,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::DeleteSelectedNodes),
		FCanExecuteAction::CreateSP(this, &FDialogueAssetEditor::CanDeleteNodes));

	GraphEditorCommands->MapAction(Commands.Copy,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::CopySelectedNodes),
		FCanExecuteAction::CreateSP(this, &FDialogueAssetEditor::CanCopyNodes));

	GraphEditorCommands->MapAction(Commands.Cut,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::CutSelectedNodes),
		FCanExecuteAction::CreateSP(this, &FDialogueAssetEditor::CanDeleteNodes));

	GraphEditorCommands->MapAction(Commands.Paste,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::PasteNodes),
		FCanExecuteAction::CreateSP(this, &FDialogueAssetEditor::CanPasteNodes));

	GraphEditorCommands->MapAction(Commands.Duplicate,
		FExecuteAction::CreateSP(this, &FDialogueAssetEditor::DuplicateNodes),
		FCanExecuteAction::CreateSP(this, &FDialogueAssetEditor::CanCopyNodes));
}

void FDialogueAssetEditor::OnSelectionChanged(const FGraphPanelSelectionSet& NewSelection)
{
	if (!DetailsView.IsValid())
	{
		return;
	}

	TArray<UObject*> Selected;
	for (UObject* Object : NewSelection)
	{
		if (Object)
		{
			Selected.Add(Object);
		}
	}

	// Nic nie zaznaczone -> ustawienia calego assetu (StartSelection + podglad danych runtime)
	if (Selected.IsEmpty())
	{
		DetailsView->SetObject(DialogueAsset.Get());
	}
	else
	{
		DetailsView->SetObjects(Selected);
	}
}

// ---------------------------------------------------------------------------
// Kompilacja

void FDialogueAssetEditor::OnObjectModified(UObject* Object)
{
	const UDialogueGraph* Graph = GetGraph();
	if (Graph && Object && (Object == Graph || Object->IsIn(Graph)))
	{
		RequestCompile();
	}
}

void FDialogueAssetEditor::NotifyPostChange(const FPropertyChangedEvent& PropertyChangedEvent, FProperty* PropertyThatChanged)
{
	RequestCompile();
}

void FDialogueAssetEditor::PostUndo(bool bSuccess)
{
	if (GraphEditor.IsValid())
	{
		GraphEditor->ClearSelectionSet();
		GraphEditor->NotifyGraphChanged();
	}
	RequestCompile();
}

void FDialogueAssetEditor::PostRedo(bool bSuccess)
{
	PostUndo(bSuccess);
}

void FDialogueAssetEditor::Tick(float DeltaTime)
{
	if (bCompilePending)
	{
		CompileNow();
	}
}

TStatId FDialogueAssetEditor::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(FDialogueAssetEditor, STATGROUP_Tickables);
}

void FDialogueAssetEditor::CompileNow()
{
	bCompilePending = false;
	if (UDialogueAsset* Asset = DialogueAsset.Get())
	{
		FDialogueGraphCompiler::Compile(Asset);
	}
}

// ---------------------------------------------------------------------------
// Komendy

void FDialogueAssetEditor::SelectAllNodes()
{
	if (GraphEditor.IsValid())
	{
		GraphEditor->SelectAllNodes();
	}
}

bool FDialogueAssetEditor::CanDeleteNodes() const
{
	if (!GraphEditor.IsValid())
	{
		return false;
	}
	for (UObject* Object : GraphEditor->GetSelectedNodes())
	{
		const UEdGraphNode* Node = Cast<UEdGraphNode>(Object);
		if (Node && Node->CanUserDeleteNode())
		{
			return true;
		}
	}
	return false;
}

void FDialogueAssetEditor::DeleteSelectedNodes()
{
	UDialogueGraph* Graph = GetGraph();
	if (!GraphEditor.IsValid() || !Graph)
	{
		return;
	}

	const FScopedTransaction Transaction(FGenericCommands::Get().Delete->GetDescription());
	Graph->Modify();

	const FGraphPanelSelectionSet Selected = GraphEditor->GetSelectedNodes();
	GraphEditor->ClearSelectionSet();

	for (UObject* Object : Selected)
	{
		UEdGraphNode* Node = Cast<UEdGraphNode>(Object);
		if (!Node || !Node->CanUserDeleteNode())
		{
			continue;
		}

		// Polaczone wezly tez sie zmieniaja (zrywamy linki) - musza trafic do undo
		for (UEdGraphPin* Pin : Node->Pins)
		{
			for (UEdGraphPin* Linked : Pin->LinkedTo)
			{
				if (Linked && Linked->GetOwningNode())
				{
					Linked->GetOwningNode()->Modify();
				}
			}
		}

		Node->Modify();
		Node->DestroyNode();
	}

	GraphEditor->NotifyGraphChanged();
	RequestCompile();
}

bool FDialogueAssetEditor::CanCopyNodes() const
{
	if (!GraphEditor.IsValid())
	{
		return false;
	}
	for (UObject* Object : GraphEditor->GetSelectedNodes())
	{
		const UEdGraphNode* Node = Cast<UEdGraphNode>(Object);
		if (Node && Node->CanDuplicateNode())
		{
			return true;
		}
	}
	return false;
}

void FDialogueAssetEditor::CopySelectedNodes()
{
	if (!GraphEditor.IsValid())
	{
		return;
	}

	FGraphPanelSelectionSet ToExport;
	for (UObject* Object : GraphEditor->GetSelectedNodes())
	{
		if (UEdGraphNode* Node = Cast<UEdGraphNode>(Object))
		{
			if (Node->CanDuplicateNode())
			{
				Node->PrepareForCopying();
				ToExport.Add(Node);
			}
		}
	}

	FString ExportedText;
	FEdGraphUtilities::ExportNodesToText(ToExport, ExportedText);
	FPlatformApplicationMisc::ClipboardCopy(*ExportedText);
}

void FDialogueAssetEditor::CutSelectedNodes()
{
	CopySelectedNodes();
	DeleteSelectedNodes();
}

bool FDialogueAssetEditor::CanPasteNodes() const
{
	const UDialogueGraph* Graph = GetGraph();
	if (!Graph)
	{
		return false;
	}
	FString ClipboardContent;
	FPlatformApplicationMisc::ClipboardPaste(ClipboardContent);
	return FEdGraphUtilities::CanImportNodesFromText(Graph, ClipboardContent);
}

void FDialogueAssetEditor::PasteNodes()
{
	UDialogueGraph* Graph = GetGraph();
	if (!GraphEditor.IsValid() || !Graph)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("PasteNodes", "Paste Dialogue Nodes"));
	Graph->Modify();
	GraphEditor->ClearSelectionSet();

	FString TextToImport;
	FPlatformApplicationMisc::ClipboardPaste(TextToImport);

	TSet<UEdGraphNode*> PastedNodes;
	FEdGraphUtilities::ImportNodesFromText(Graph, TextToImport, PastedNodes);

	// Wklejamy obok oryginalu, z zachowaniem ukladu
	constexpr int32 PasteOffset = 60;
	for (UEdGraphNode* Node : PastedNodes)
	{
		Node->NodePosX += PasteOffset;
		Node->NodePosY += PasteOffset;
		Node->CreateNewGuid();
		GraphEditor->SetNodeSelection(Node, true);
	}

	GraphEditor->NotifyGraphChanged();
	RequestCompile();
}

void FDialogueAssetEditor::DuplicateNodes()
{
	CopySelectedNodes();
	PasteNodes();
}

#undef LOCTEXT_NAMESPACE

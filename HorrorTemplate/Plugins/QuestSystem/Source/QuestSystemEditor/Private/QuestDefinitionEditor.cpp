// Quest System plugin - editor

#include "QuestDefinitionEditor.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphSchema.h"
#include "Framework/Commands/GenericCommands.h"
#include "IDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "QuestDefinition.h"
#include "QuestGraphCompiler.h"
#include "QuestSystemTypes.h"
#include "ScopedTransaction.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "QuestDefinitionEditor"

namespace QuestDefinitionEditorPrivate
{
	const FName AppIdentifier(TEXT("QuestDefinitionEditorApp"));
	const FName GraphTabId(TEXT("QuestDefinitionEditor_Graph"));
	const FName DetailsTabId(TEXT("QuestDefinitionEditor_Details"));
}

FQuestDefinitionEditor::~FQuestDefinitionEditor()
{
	if (UQuestDefinition* Quest = QuestAsset.Get())
	{
		if (Quest->EdGraph && GraphChangedHandle.IsValid())
		{
			Quest->EdGraph->RemoveOnGraphChangedHandler(GraphChangedHandle);
		}
	}
}

void FQuestDefinitionEditor::InitQuestEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UQuestDefinition* Quest)
{
	using namespace QuestDefinitionEditorPrivate;

	QuestAsset = Quest;
	FQuestGraphCompiler::GetOrCreateGraph(Quest);

	BindGraphCommands();
	CreateWidgets();

	const TSharedRef<FTabManager::FLayout> QuestLayout = FTabManager::NewLayout(TEXT("Standalone_QuestDefinitionEditor_Layout_v1"))
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.7f)
				->SetHideTabWell(true)
				->AddTab(GraphTabId, ETabState::OpenedTab)
			)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.3f)
				->AddTab(DetailsTabId, ETabState::OpenedTab)
			)
		);

	InitAssetEditor(Mode, InitToolkitHost, AppIdentifier, QuestLayout, true, true, Quest);

	if (Quest->EdGraph)
	{
		GraphChangedHandle = Quest->EdGraph->AddOnGraphChangedHandler(FOnGraphChanged::FDelegate::CreateSP(this, &FQuestDefinitionEditor::OnGraphChanged));
	}

	Compile();
}

// =====================================================================================================================
// Tabs
// =====================================================================================================================

void FQuestDefinitionEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	using namespace QuestDefinitionEditorPrivate;

	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceMenu", "Quest Editor"));
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	InTabManager->RegisterTabSpawner(GraphTabId, FOnSpawnTab::CreateSP(this, &FQuestDefinitionEditor::SpawnGraphTab))
		.SetDisplayName(LOCTEXT("GraphTab", "Quest Graph"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());

	InTabManager->RegisterTabSpawner(DetailsTabId, FOnSpawnTab::CreateSP(this, &FQuestDefinitionEditor::SpawnDetailsTab))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
}

void FQuestDefinitionEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	using namespace QuestDefinitionEditorPrivate;

	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
	InTabManager->UnregisterTabSpawner(GraphTabId);
	InTabManager->UnregisterTabSpawner(DetailsTabId);
}

TSharedRef<SDockTab> FQuestDefinitionEditor::SpawnGraphTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("GraphTabLabel", "Quest Graph"))
		[
			GraphEditor.ToSharedRef()
		];
}

TSharedRef<SDockTab> FQuestDefinitionEditor::SpawnDetailsTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTabLabel", "Details"))
		[
			DetailsView.ToSharedRef()
		];
}

FName FQuestDefinitionEditor::GetToolkitFName() const
{
	return FName(TEXT("QuestDefinitionEditor"));
}

FText FQuestDefinitionEditor::GetBaseToolkitName() const
{
	return LOCTEXT("ToolkitName", "Quest Editor");
}

FString FQuestDefinitionEditor::GetWorldCentricTabPrefix() const
{
	return TEXT("Quest ");
}

FLinearColor FQuestDefinitionEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.9f, 0.6f, 0.1f, 0.5f);
}

// =====================================================================================================================
// Widgets
// =====================================================================================================================

void FQuestDefinitionEditor::CreateWidgets()
{
	UQuestDefinition* Quest = QuestAsset.Get();

	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.NotifyHook = this;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsView = PropertyEditor.CreateDetailView(DetailsArgs);
	DetailsView->SetObject(Quest);

	FGraphAppearanceInfo Appearance;
	Appearance.CornerText = LOCTEXT("CornerText", "QUEST");

	SGraphEditor::FGraphEditorEvents Events;
	Events.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP(this, &FQuestDefinitionEditor::OnSelectionChanged);

	const TSharedRef<SWidget> StatusBar = SNew(SBorder)
		.Padding(FMargin(8.f, 4.f))
		[
			SNew(STextBlock)
			.Text_Lambda([this]() { return GetStatusText(); })
			.ColorAndOpacity_Lambda([this]() { return GetStatusColor(); })
			.AutoWrapText(true)
		];

	GraphEditor = SNew(SGraphEditor)
		.AdditionalCommands(GraphCommands)
		.IsEditable(true)
		.Appearance(Appearance)
		.TitleBar(StatusBar)
		.GraphToEdit(Quest ? Quest->EdGraph.Get() : nullptr)
		.GraphEvents(Events);
}

void FQuestDefinitionEditor::BindGraphCommands()
{
	if (GraphCommands.IsValid())
	{
		return;
	}

	GraphCommands = MakeShared<FUICommandList>();

	GraphCommands->MapAction(FGenericCommands::Get().Delete,
		FExecuteAction::CreateSP(this, &FQuestDefinitionEditor::DeleteSelectedNodes),
		FCanExecuteAction::CreateSP(this, &FQuestDefinitionEditor::CanDeleteSelectedNodes));

	GraphCommands->MapAction(FGenericCommands::Get().SelectAll,
		FExecuteAction::CreateSP(this, &FQuestDefinitionEditor::SelectAllNodes));
}

// =====================================================================================================================
// Graph events
// =====================================================================================================================

void FQuestDefinitionEditor::OnSelectionChanged(const FGraphPanelSelectionSet& Selection)
{
	if (!DetailsView.IsValid())
	{
		return;
	}

	TArray<UObject*> Objects;
	for (UObject* Object : Selection)
	{
		if (Object)
		{
			Objects.Add(Object);
		}
	}

	if (Objects.IsEmpty())
	{
		// Nothing selected: show the quest itself (title, requirements, rewards...).
		if (UQuestDefinition* Quest = QuestAsset.Get())
		{
			Objects.Add(Quest);
		}
	}

	DetailsView->SetObjects(Objects);
}

void FQuestDefinitionEditor::OnGraphChanged(const FEdGraphEditAction& Action)
{
	Compile();
}

void FQuestDefinitionEditor::NotifyPostChange(const FPropertyChangedEvent& PropertyChangedEvent, FProperty* PropertyThatChanged)
{
	Compile();
}

void FQuestDefinitionEditor::PostUndo(bool bSuccess)
{
	if (GraphEditor.IsValid())
	{
		GraphEditor->ClearSelectionSet();
		GraphEditor->NotifyGraphChanged();
	}
	Compile();
}

void FQuestDefinitionEditor::SaveAsset_Execute()
{
	Compile();
	FAssetEditorToolkit::SaveAsset_Execute();
}

void FQuestDefinitionEditor::DeleteSelectedNodes()
{
	UQuestDefinition* Quest = QuestAsset.Get();
	if (!GraphEditor.IsValid() || !Quest || !Quest->EdGraph)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("DeleteNodes", "Delete Quest Nodes"));
	Quest->EdGraph->Modify();

	const FGraphPanelSelectionSet Selection = GraphEditor->GetSelectedNodes();
	GraphEditor->ClearSelectionSet();

	for (UObject* Object : Selection)
	{
		UEdGraphNode* Node = Cast<UEdGraphNode>(Object);
		if (Node && Node->CanUserDeleteNode())
		{
			Node->Modify();
			if (const UEdGraphSchema* Schema = Node->GetSchema())
			{
				Schema->BreakNodeLinks(*Node);
			}
			Node->DestroyNode();
		}
	}

	Quest->EdGraph->NotifyGraphChanged();
}

bool FQuestDefinitionEditor::CanDeleteSelectedNodes() const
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

void FQuestDefinitionEditor::SelectAllNodes()
{
	if (GraphEditor.IsValid())
	{
		GraphEditor->SelectAllNodes();
	}
}

// =====================================================================================================================
// Compile
// =====================================================================================================================

void FQuestDefinitionEditor::Compile()
{
	UQuestDefinition* Quest = QuestAsset.Get();
	if (!Quest || bCompiling)
	{
		return;
	}

	TGuardValue<bool> Guard(bCompiling, true);
	const FQuestGraphCompileResult Result = FQuestGraphCompiler::Compile(Quest);

	bHasErrors = Result.HasErrors();
	bHasWarnings = !Result.Warnings.IsEmpty();

	TArray<FString> Lines;
	for (const FText& Error : Result.Errors)
	{
		Lines.Add(FString(TEXT("Error: ")) + Error.ToString());
	}
	for (const FText& Warning : Result.Warnings)
	{
		Lines.Add(FString(TEXT("Warning: ")) + Warning.ToString());
	}

	StatusText = Lines.IsEmpty()
		? FText::Format(LOCTEXT("StatusOk", "Quest graph OK - {0} step(s)."), Quest->Steps.Num())
		: FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FSlateColor FQuestDefinitionEditor::GetStatusColor() const
{
	if (bHasErrors)
	{
		return FSlateColor(FLinearColor(1.f, 0.35f, 0.35f));
	}
	if (bHasWarnings)
	{
		return FSlateColor(FLinearColor(1.f, 0.8f, 0.3f));
	}
	return FSlateColor(FLinearColor(0.6f, 0.9f, 0.6f));
}

#undef LOCTEXT_NAMESPACE

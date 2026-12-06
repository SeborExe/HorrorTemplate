#include "SDialogueGraphNode.h"

#include "DialogueGraphNodes.h"
#include "Logging/TokenizedMessage.h"
#include "SGraphPanel.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace DialogueNodeWidgetPrivate
{
	constexpr float WrapWidth = 300.f;

	const FSlateBrush* RoundedBrush()
	{
		return FAppStyle::GetBrush(TEXT("Graph.StateNode.Body"));
	}
}

// ---------------------------------------------------------------------------
// Pin

void SDialogueGraphPin::Construct(const FArguments& InArgs, UEdGraphPin* InPin)
{
	SGraphPin::Construct(SGraphPin::FArguments(), InPin);
	SetShowLabel(false);
}

// ---------------------------------------------------------------------------
// Node

void SDialogueGraphNode::Construct(const FArguments& InArgs, UDialogueGraphNode* InNode)
{
	GraphNode = InNode;
	SetCursor(EMouseCursor::CardinalCross);
	UpdateGraphNode();
}

UDialogueGraphNode* SDialogueGraphNode::GetDialogueNode() const
{
	return Cast<UDialogueGraphNode>(GraphNode);
}

TSharedPtr<SGraphPin> SDialogueGraphNode::CreatePinWidget(UEdGraphPin* Pin) const
{
	return SNew(SDialogueGraphPin, Pin);
}

void SDialogueGraphNode::UpdateGraphNode()
{
	using namespace DialogueNodeWidgetPrivate;

	InputPins.Empty();
	OutputPins.Empty();
	RightNodeBox.Reset();
	LeftNodeBox.Reset();

	GetOrAddSlot(ENodeZone::Center)
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Center)
	[
		// Obramowanie: zaznaczenie / blad / ostrzezenie
		SNew(SBorder)
		.BorderImage(RoundedBrush())
		.BorderBackgroundColor(this, &SDialogueGraphNode::GetOutlineColor)
		.Padding(2.f)
		[
			// Wnetrze w kolorze typu wezla
			SNew(SBorder)
			.BorderImage(RoundedBrush())
			.BorderBackgroundColor(this, &SDialogueGraphNode::GetBodyColor)
			.Padding(FMargin(0.f, 6.f))
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SAssignNew(LeftNodeBox, SVerticalBox)
				]

				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.Padding(FMargin(6.f, 0.f))
				[
					SNew(SBox)
					.MinDesiredWidth(200.f)
					.MaxDesiredWidth(WrapWidth + 20.f)
					[
						SNew(SVerticalBox)

						// Naglowek: [numer] TYTUL
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SHorizontalBox)

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							.Padding(FMargin(0.f, 0.f, 6.f, 0.f))
							[
								SNew(SBorder)
								.BorderImage(RoundedBrush())
								.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
								.Padding(FMargin(6.f, 1.f))
								.Visibility(this, &SDialogueGraphNode::GetOrderVisibility)
								[
									SNew(STextBlock)
									.Text(this, &SDialogueGraphNode::GetOrderText)
									.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
									.ColorAndOpacity(FLinearColor::White)
								]
							]

							+ SHorizontalBox::Slot()
							.FillWidth(1.f)
							.VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(this, &SDialogueGraphNode::GetHeaderText)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
								.ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.8f))
							]
						]

						// Tekst kwestii / opcji
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.f, 4.f, 0.f, 0.f))
						[
							SNew(STextBlock)
							.Text(this, &SDialogueGraphNode::GetBodyText)
							.Visibility(this, &SDialogueGraphNode::GetBodyVisibility)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 10))
							.ColorAndOpacity(FLinearColor::White)
							.WrapTextAt(WrapWidth)
						]

						// Warunki / akcje / informacje
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.f, 5.f, 0.f, 0.f))
						[
							SNew(STextBlock)
							.Text(this, &SDialogueGraphNode::GetDetailsText)
							.Visibility(this, &SDialogueGraphNode::GetDetailsVisibility)
							.Font(FCoreStyle::GetDefaultFontStyle("Italic", 8))
							.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
							.WrapTextAt(WrapWidth)
						]

						// Bledy / ostrzezenia z kompilacji
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.f, 5.f, 0.f, 0.f))
						[
							SNew(SBorder)
							.BorderImage(RoundedBrush())
							.BorderBackgroundColor(this, &SDialogueGraphNode::GetMessageColor)
							.Padding(FMargin(5.f, 2.f))
							.Visibility(this, &SDialogueGraphNode::GetMessageVisibility)
							[
								SNew(STextBlock)
								.Text(this, &SDialogueGraphNode::GetMessageText)
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
								.ColorAndOpacity(FLinearColor::White)
								.WrapTextAt(WrapWidth)
							]
						]
					]
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SAssignNew(RightNodeBox, SVerticalBox)
				]
			]
		]
	];

	CreatePinWidgets();
}

bool SDialogueGraphNode::IsNodeSelected() const
{
	const TSharedPtr<SGraphPanel> Panel = const_cast<SDialogueGraphNode*>(this)->GetOwnerPanel();
	return Panel.IsValid() && Panel->SelectionManager.SelectedNodes.Contains(GraphNode);
}

FSlateColor SDialogueGraphNode::GetOutlineColor() const
{
	if (IsNodeSelected())
	{
		return FLinearColor(1.f, 0.65f, 0.1f);
	}
	if (GraphNode && GraphNode->bHasCompilerMessage)
	{
		return GraphNode->ErrorType <= EMessageSeverity::Error
			? FLinearColor(0.85f, 0.1f, 0.1f)
			: FLinearColor(0.8f, 0.65f, 0.05f);
	}
	return FLinearColor(0.02f, 0.02f, 0.02f);
}

FSlateColor SDialogueGraphNode::GetBodyColor() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node ? Node->GetBodyColor() : FLinearColor::Gray;
}

FText SDialogueGraphNode::GetOrderText() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node ? FText::AsNumber(Node->GetOrderNumber()) : FText::GetEmpty();
}

EVisibility SDialogueGraphNode::GetOrderVisibility() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node && Node->GetOrderNumber() != INDEX_NONE ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SDialogueGraphNode::GetHeaderText() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node ? Node->GetHeaderText() : FText::GetEmpty();
}

FText SDialogueGraphNode::GetBodyText() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node ? Node->GetBodyText() : FText::GetEmpty();
}

EVisibility SDialogueGraphNode::GetBodyVisibility() const
{
	return GetBodyText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
}

FText SDialogueGraphNode::GetDetailsText() const
{
	const UDialogueGraphNode* Node = GetDialogueNode();
	return Node ? Node->GetDetailsText() : FText::GetEmpty();
}

EVisibility SDialogueGraphNode::GetDetailsVisibility() const
{
	return GetDetailsText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
}

FText SDialogueGraphNode::GetMessageText() const
{
	return GraphNode ? FText::FromString(GraphNode->ErrorMsg) : FText::GetEmpty();
}

FSlateColor SDialogueGraphNode::GetMessageColor() const
{
	return GraphNode && GraphNode->ErrorType <= EMessageSeverity::Error
		? FLinearColor(0.55f, 0.05f, 0.05f)
		: FLinearColor(0.5f, 0.4f, 0.02f);
}

EVisibility SDialogueGraphNode::GetMessageVisibility() const
{
	return GraphNode && GraphNode->bHasCompilerMessage ? EVisibility::Visible : EVisibility::Collapsed;
}

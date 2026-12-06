#pragma once

#include "CoreMinimal.h"
#include "SGraphNode.h"
#include "SGraphPin.h"

class UDialogueGraphNode;

/** Pin bez etykiety (wejscie po lewej, wyjscie po prawej). */
class SDialogueGraphPin : public SGraphPin
{
public:
	SLATE_BEGIN_ARGS(SDialogueGraphPin) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UEdGraphPin* InPin);
};

/**
 * Wyglad wezla dialogu:
 *   [numer] NAGLOWEK
 *   tekst kwestii / opcji
 *   Wymaga: ... / Blokuje: ... / Akcja: ...
 *   [bledy i ostrzezenia]
 */
class SDialogueGraphNode : public SGraphNode
{
public:
	SLATE_BEGIN_ARGS(SDialogueGraphNode) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UDialogueGraphNode* InNode);

	virtual void UpdateGraphNode() override;

protected:
	virtual TSharedPtr<SGraphPin> CreatePinWidget(UEdGraphPin* Pin) const override;

private:
	UDialogueGraphNode* GetDialogueNode() const;
	bool IsNodeSelected() const;

	FSlateColor GetOutlineColor() const;
	FSlateColor GetBodyColor() const;

	FText GetOrderText() const;
	EVisibility GetOrderVisibility() const;
	FText GetHeaderText() const;
	FText GetBodyText() const;
	EVisibility GetBodyVisibility() const;
	FText GetDetailsText() const;
	EVisibility GetDetailsVisibility() const;
	FText GetMessageText() const;
	FSlateColor GetMessageColor() const;
	EVisibility GetMessageVisibility() const;
};

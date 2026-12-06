#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphSchema.h"
#include "Templates/SubclassOf.h"
#include "DialogueGraphSchema.generated.h"

class UDialogueGraphNode;

/** Akcja z menu kontekstowego: "dodaj wezel X". */
USTRUCT()
struct FDialogueGraphSchemaAction_NewNode : public FEdGraphSchemaAction
{
	GENERATED_BODY()

	UPROPERTY()
	TSubclassOf<UDialogueGraphNode> NodeClass;

	FDialogueGraphSchemaAction_NewNode() = default;

	FDialogueGraphSchemaAction_NewNode(FText InCategory, FText InMenuDesc, FText InToolTip, int32 InGrouping, TSubclassOf<UDialogueGraphNode> InNodeClass)
		: FEdGraphSchemaAction(MoveTemp(InCategory), MoveTemp(InMenuDesc), MoveTemp(InToolTip), InGrouping)
		, NodeClass(InNodeClass)
	{
	}

	using FEdGraphSchemaAction::PerformAction;

	// Silnik ma dwie wersje (FVector2D i FVector2f) - obslugujemy obie.
	virtual UEdGraphNode* PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode = true) override;
	virtual UEdGraphNode* PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode = true) override;

private:
	UEdGraphNode* SpawnNode(UEdGraph* ParentGraph, UEdGraphPin* FromPin, int32 PosX, int32 PosY, bool bSelectNewNode);
};

/**
 * Reguly grafu dialogu:
 *  - Start   -> jedna Kwestia
 *  - Kwestia -> dowolna liczba Kwestii / Warunkow (Continue: pierwszy dostepny od gory)
 *               ALBO dowolna liczba Opcji (nie oba naraz)
 *  - Opcja   -> dowolna liczba Kwestii / Warunkow (pierwszy dostepny od gory; nic = koniec rozmowy)
 *  - Warunek -> jedna Kwestia (albo nic = koniec rozmowy)
 */
UCLASS()
class UDialogueGraphSchema : public UEdGraphSchema
{
	GENERATED_BODY()

public:
	virtual void CreateDefaultNodesForGraph(UEdGraph& Graph) const override;
	virtual void GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const override;
	virtual const FPinConnectionResponse CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const override;
	virtual FLinearColor GetPinTypeColor(const FEdGraphPinType& PinType) const override;
	virtual bool ShouldHidePinDefaultValue(UEdGraphPin* Pin) const override { return true; }
};

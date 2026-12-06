#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "DialogueGraph.generated.h"

class UDialogueAsset;

/**
 * Graf dialogu. Zyje wewnatrz UDialogueAsset (UDialogueAsset::EdGraph), tylko w edytorze.
 */
UCLASS()
class UDialogueGraph : public UEdGraph
{
	GENERATED_BODY()

public:
	UDialogueAsset* GetDialogueAsset() const;

	/** Tworzy wezel danego typu w grafie (bez transakcji - wolajacy decyduje o undo). */
	template <typename TNode>
	static TNode* SpawnNode(UEdGraph& Graph, int32 PosX, int32 PosY, bool bUserAction = false)
	{
		TNode* Node = NewObject<TNode>(&Graph, NAME_None, RF_Transactional);
		Node->CreateNewGuid();
		Node->NodePosX = PosX;
		Node->NodePosY = PosY;
		Graph.AddNode(Node, bUserAction, /*bSelectNewNode*/ false);
		Node->PostPlacedNewNode();
		Node->AllocateDefaultPins();
		return Node;
	}
};

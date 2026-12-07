// Quest System plugin - editor

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"
#include "QuestDefinition.h"
#include "QuestGraphNodes.generated.h"

/** Base of all quest graph nodes. */
UCLASS(Abstract)
class UQuestGraphNode : public UEdGraphNode
{
	GENERATED_BODY()

public:
	UEdGraphPin* GetInputPin() const;

	/** Node connected to the given output pin, nullptr if the pin is not connected. */
	static UQuestGraphNode* GetLinkedNode(const UEdGraphPin* OutputPin);

	virtual bool CanCreateUnderSpecifiedSchema(const UEdGraphSchema* Schema) const override;

	/** Any link change recompiles the quest (the editor listens to graph changes). */
	virtual void PinConnectionListChanged(UEdGraphPin* Pin) override;
};

/** Entry point of the quest. Exactly one per graph, cannot be deleted. */
UCLASS()
class UQuestGraphNode_Start : public UQuestGraphNode
{
	GENERATED_BODY()

public:
	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;
	virtual FText GetTooltipText() const override;
	virtual bool CanUserDeleteNode() const override { return false; }
	virtual bool CanDuplicateNode() const override { return false; }

	UEdGraphPin* GetOutputPin() const;
};

/** A quest step: objectives -> Success pin, plus one output pin per branch (e.g. "Fail"). */
UCLASS()
class UQuestGraphNode_Step : public UQuestGraphNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Step", meta = (ShowOnlyInnerProperties))
	FQuestStep Step;

	virtual void AllocateDefaultPins() override;
	virtual void ReconstructNode() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;
	virtual FText GetTooltipText() const override;
	virtual void PostPlacedNewNode() override;
	virtual void PostPasteNode() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	UEdGraphPin* GetSuccessPin() const;
	UEdGraphPin* GetBranchPin(const FGuid& BranchId) const;

	static FName MakeBranchPinName(const FGuid& BranchId) { return FName(*BranchId.ToString(EGuidFormats::Digits)); }

	/** Gives every branch a unique id (new array entries and duplicated entries start with an empty / copied one). */
	void EnsureBranchIds();
};

UENUM()
enum class EQuestGraphEndResult : uint8
{
	Completed,
	Failed
};

/** Ends the quest as completed or failed. */
UCLASS()
class UQuestGraphNode_End : public UQuestGraphNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "End")
	EQuestGraphEndResult Result = EQuestGraphEndResult::Completed;

	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;
	virtual FText GetTooltipText() const override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
};

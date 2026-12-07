// Quest System plugin - editor

#pragma once

#include "CoreMinimal.h"

class UEdGraph;
class UQuestDefinition;

struct FQuestGraphCompileResult
{
	TArray<FText> Errors;
	TArray<FText> Warnings;

	bool HasErrors() const { return !Errors.IsEmpty(); }
};

/** Turns the editor graph of a quest into the runtime data (UQuestDefinition::Steps + StartTransition). */
struct FQuestGraphCompiler
{
	/** Returns the quest's graph, creating it (with a Start node) if the asset does not have one yet. */
	static UEdGraph* GetOrCreateGraph(UQuestDefinition* Quest);

	/** Rebuilds the runtime data from the graph. Only dirties the asset when the data actually changed. */
	static FQuestGraphCompileResult Compile(UQuestDefinition* Quest);
};

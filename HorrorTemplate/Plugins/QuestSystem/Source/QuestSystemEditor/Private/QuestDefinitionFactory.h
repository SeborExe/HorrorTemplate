// Quest System plugin - editor

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "QuestDefinitionFactory.generated.h"

/** Content Browser > Add > Gameplay > Quest. Creates the asset together with its graph (Start node). */
UCLASS()
class UQuestDefinitionFactory : public UFactory
{
	GENERATED_BODY()

public:
	UQuestDefinitionFactory();

	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual FText GetDisplayName() const override;
};

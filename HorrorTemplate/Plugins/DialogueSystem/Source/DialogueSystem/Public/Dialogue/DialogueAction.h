// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DialogueAction.generated.h"

class APlayerController;
class AActor;
class UWorld;

/**
 * Akcja wykonywana po wybraniu opcji dialogowej.
 * Dziedzicz w C++ albo w Blueprincie i nadpisz Execute.
 */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced, CollapseCategories)
class DIALOGUESYSTEM_API UDialogueAction : public UObject
{
	GENERATED_BODY()

public:
	// Wywolywane przez UDialogueComponent
	void Run(APlayerController* PlayerController, AActor* Speaker, UWorld* World);
	virtual UWorld* GetWorld() const override;

	UFUNCTION(BlueprintNativeEvent, Category = "Dialogue")
	FText GetDescription() const;
	virtual FText GetDescription_Implementation() const;

protected:
	/**
	 * @param PlayerController  kontroler gracza prowadzacego rozmowe (moze byc null, jesli
	 *                          dialog odpalono bez PlayerControllera). Rzutuj na swoja klase.
	 * @param Speaker           NPC, z ktorym rozmawiamy (wlasciciel DialogueComponent)
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Dialogue")
	void Execute(APlayerController* PlayerController, AActor* Speaker);
	virtual void Execute_Implementation(APlayerController* PlayerController, AActor* Speaker) {}

private:
	TWeakObjectPtr<UWorld> ExecutingWorld;
};

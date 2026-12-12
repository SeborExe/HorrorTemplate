// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Dialogue/DialogueComponent.h"
#include "DialogueMainWidget.generated.h"

/**
 * Bazowa klasa widoku dialogu (WBP_DialogueMainWidget).
 * Blueprint implementuje BP_ShowNode i wola RequestContinue / RequestSelectOption z przyciskow.
 */
UCLASS(Blueprintable, BlueprintType)
class DIALOGUESYSTEM_API UDialogueMainWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void SetDialogue(UDialogueComponent* InDialogue);

	/**
	 * true = na czas rozmowy widget sam ustawia UI input mode, kursor i blokuje ruch/rozgladanie,
	 * a po zamknieciu przywraca Game input mode. Wylacz, jesli robi to Twoj PlayerController.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Dialogue")
	bool bManageInputMode = true;

	/** Ustawiane przez UDialogueFunctionLibrary, gdy widget dodano do viewportu (bez stacka CommonUI). */
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Dialogue")
	bool bRemoveFromParentOnDeactivated = false;

protected:

	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	UFUNCTION()
	void HandleNodeEntered(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options);
	UFUNCTION()
	void HandleDialogueEnded();

	UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
	void BP_ShowNode(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options);

	// Nowa kwestia do pokazania. Domyslnie wola BP_ShowNode - klasy C++ moga dodac swoje (pisanie, glos...)
	virtual void NativeShowNode(const FDialogueNode& Node, const TArray<FDialogueOptionView>& Options);

	// Komponent prowadzonej rozmowy (null po jej koncu)
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	UDialogueComponent* GetDialogueComponent() const { return Dialogue.Get(); }

	// Wolane z przyciskow w Widgecie
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void RequestContinue();
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void RequestSelectOption(int32 OptionIndex);

private:

	void Unbind();
	void ApplyDialogueInput();
	void RestoreGameInput();

	TWeakObjectPtr<UDialogueComponent> Dialogue;
	bool bInputApplied = false;
};

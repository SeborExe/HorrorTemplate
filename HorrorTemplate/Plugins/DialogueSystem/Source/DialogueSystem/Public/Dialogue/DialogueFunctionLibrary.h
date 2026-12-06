// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Dialogue/DialogueRequirements.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"
#include "DialogueFunctionLibrary.generated.h"

class APlayerController;
class UCommonActivatableWidgetContainerBase;
class UDialogueComponent;
class UDialogueMainWidget;

UCLASS()
class DIALOGUESYSTEM_API UDialogueFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Rozpoczyna rozmowe i pokazuje widget (odpowiednik ALombardPlayerController::BeginDialogue).
	 *
	 * @param WidgetClass  np. WBP_DialogueMainWidget. Null = tylko logika, bez UI.
	 * @param WidgetStack  stack CommonUI (np. Modal z Twojego layoutu). Null = widget trafia do viewportu.
	 * @return utworzony widget (null, gdy dialog sie nie rozpoczal albo nie podano klasy)
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue", meta = (DefaultToSelf = "PlayerController"))
	static UDialogueMainWidget* BeginDialogue(APlayerController* PlayerController, UDialogueComponent* DialogueComponent,
		TSubclassOf<UDialogueMainWidget> WidgetClass, UCommonActivatableWidgetContainerBase* WidgetStack, bool& bStarted);

	/** Tagi gracza wg IDialogueStateProvider - przydatne w Blueprintowych UDialogueCondition. */
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	static FGameplayTagContainer GetDialogueTags(const FDialogueSystemContext& Context);

	/** Obiekt implementujacy IDialogueStateProvider dla tego kontekstu (albo null). */
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	static UObject* GetDialogueStateProvider(const FDialogueSystemContext& Context);
};

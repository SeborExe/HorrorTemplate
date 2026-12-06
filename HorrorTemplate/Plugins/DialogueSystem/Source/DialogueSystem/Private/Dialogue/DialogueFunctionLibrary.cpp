// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueFunctionLibrary.h"

#include "Blueprint/UserWidget.h"
#include "Dialogue/DialogueComponent.h"
#include "Dialogue/DialogueRequirements.h"
#include "Dialogue/UI/DialogueMainWidget.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

UDialogueMainWidget* UDialogueFunctionLibrary::BeginDialogue(APlayerController* PlayerController, UDialogueComponent* DialogueComponent,
	TSubclassOf<UDialogueMainWidget> WidgetClass, UCommonActivatableWidgetContainerBase* WidgetStack, bool& bStarted)
{
	bStarted = DialogueComponent && DialogueComponent->StartDialogue(PlayerController);
	if (!bStarted || !WidgetClass || !PlayerController)
	{
		return nullptr;
	}

	if (WidgetStack)
	{
		return WidgetStack->AddWidget<UDialogueMainWidget>(WidgetClass,
			[DialogueComponent](UDialogueMainWidget& Widget) { Widget.SetDialogue(DialogueComponent); });
	}

	UDialogueMainWidget* Widget = CreateWidget<UDialogueMainWidget>(PlayerController, WidgetClass);
	if (!Widget)
	{
		return nullptr;
	}

	Widget->bRemoveFromParentOnDeactivated = true;
	Widget->SetDialogue(DialogueComponent);
	Widget->AddToViewport();
	Widget->ActivateWidget();
	return Widget;
}

FGameplayTagContainer UDialogueFunctionLibrary::GetDialogueTags(const FDialogueSystemContext& Context)
{
	FGameplayTagContainer Tags;
	Context.GetPlayerTags(Tags);
	return Tags;
}

UObject* UDialogueFunctionLibrary::GetDialogueStateProvider(const FDialogueSystemContext& Context)
{
	return Context.FindStateProvider();
}

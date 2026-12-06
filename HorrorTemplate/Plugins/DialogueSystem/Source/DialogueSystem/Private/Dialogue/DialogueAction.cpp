// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueAction.h"

#include "GameFramework/PlayerController.h"

void UDialogueAction::Run(APlayerController* PlayerController, AActor* Speaker, UWorld* World)
{
	ExecutingWorld = World;
	Execute(PlayerController, Speaker);
}

UWorld* UDialogueAction::GetWorld() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}

	return ExecutingWorld.Get();
}

FText UDialogueAction::GetDescription_Implementation() const
{
	return GetClass()->GetDisplayNameText();
}

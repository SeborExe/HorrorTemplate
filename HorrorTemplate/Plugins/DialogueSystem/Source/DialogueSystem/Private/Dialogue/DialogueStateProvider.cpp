// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueStateProvider.h"

bool IDialogueStateProvider::HasDialogueTagValue_Implementation(FGameplayTag Tag, float Value, bool bTotal) const
{
	FGameplayTagContainer Tags;
	Execute_GetDialogueTags(_getUObject(), Tags);
	return Tags.HasTagExact(Tag);
}

// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "DialogueStateProvider.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UDialogueStateProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * Zrodlo stanu gracza dla warunkow dialogu (Tag / Tag Query / Tag With Value Requirement).
 *
 * Zaimplementuj na aktorze albo komponencie. Szukane jest (pierwsze trafienie wygrywa):
 *   1. PlayerState gracza i jego komponenty
 *   2. PlayerController i jego komponenty
 *   3. Pawn gracza i jego komponenty
 *
 * W Lombardzie odpowiednikiem byl UProgressManagerComponent na PlayerState.
 */
class DIALOGUESYSTEM_API IDialogueStateProvider
{
	GENERATED_BODY()

public:
	/** Wszystkie tagi gracza (Tag Requirement, Tag Query Requirement). */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
	void GetDialogueTags(FGameplayTagContainer& OutTags) const;
	virtual void GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const {}

	/**
	 * Tag With Value Requirement.
	 * Domyslnie: true, gdy tag jest w GetDialogueTags (wartosc ignorowana).
	 * @param bTotal  w Lombardzie: true = wystarczy, ze tag istnieje (dowolna wartosc)
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
	bool HasDialogueTagValue(FGameplayTag Tag, float Value, bool bTotal) const;
	virtual bool HasDialogueTagValue_Implementation(FGameplayTag Tag, float Value, bool bTotal) const;
};

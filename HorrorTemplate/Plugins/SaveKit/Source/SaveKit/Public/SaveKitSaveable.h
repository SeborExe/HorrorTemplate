// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveKitTypes.h"
#include "SaveKitSaveable.generated.h"

UINTERFACE(MinimalAPI, Blueprintable, meta = (DisplayName = "SaveKit Saveable"))
class USaveKitSaveable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Interfejs obiektu zapisywanego przez SaveKit. Działa dla aktorów, komponentów i obiektów
 * zarejestrowanych przez USaveKitSubsystem::RegisterObject (np. subsystemy).
 *
 * Co jest zapisywane automatycznie:
 *  - wszystkie UPROPERTY z flagą SaveGame (także w Blueprintach: Details -> Advanced -> SaveGame).
 *    UWAGA: pola wewnątrz structów też muszą mieć flagę SaveGame.
 *    Zapis jest "tagowany" - dodawanie/usuwanie pól nie psuje starych save'ów.
 *  - opcjonalnie dane własne C++ w SerializeCustomData.
 */
class SAVEKIT_API ISaveKitSaveable
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "SaveKit")
	FSaveKitPolicy GetSavePolicy() const;
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const;
	
	UFUNCTION(BlueprintNativeEvent, Category = "SaveKit")
	void OnPreSave();
	virtual void OnPreSave_Implementation() {}
	
	UFUNCTION(BlueprintNativeEvent, Category = "SaveKit")
	void OnSaveDataLoaded();
	virtual void OnSaveDataLoaded_Implementation() {}
	
	UFUNCTION(BlueprintNativeEvent, Category = "SaveKit")
	void OnPostRestore();
	virtual void OnPostRestore_Implementation() {}

	/**
	 * Dane własne (tylko C++). Jedna funkcja w stylu UE::Serialize - kierunek z Ar.IsSaving()/IsLoading().
	 * Archiwum obsługuje FName/FString i referencje do UObject (jako ścieżki).
	 */
	virtual void SerializeCustomData(FArchive& Ar, int32 DataVersion) {}
};


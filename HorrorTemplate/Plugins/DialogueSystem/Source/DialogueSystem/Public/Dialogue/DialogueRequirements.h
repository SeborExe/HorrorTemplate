// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "DialogueRequirements.generated.h"

class UDialogueCondition;
class AActor;
class APlayerController;

// Kontekst rozmowy przekazywany do warunkow i akcji
USTRUCT(BlueprintType)
struct DIALOGUESYSTEM_API FDialogueSystemContext
{
	GENERATED_BODY();
	
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<AActor> Player = nullptr;
	
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<APlayerController> PlayerController = nullptr;
	
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	TObjectPtr<AActor> Speaker = nullptr;
	
	// Tagi z IDialogueStateProvider (patrz DialogueStateProvider.h). Brak providera = pusty kontener
	void GetPlayerTags(FGameplayTagContainer& OutTags) const;

	// Pierwszy obiekt implementujacy IDialogueStateProvider: PlayerState -> Controller -> Pawn (oraz ich komponenty)
	UObject* FindStateProvider() const;
};

USTRUCT(BlueprintType)
struct FDialogueRequirement
{
	GENERATED_BODY()
 
	virtual ~FDialogueRequirement() = default;
	virtual bool IsMet(const FDialogueSystemContext& Context) const { return true; }
	
	virtual FText GetDescription() const;
};

USTRUCT(BlueprintType, meta = (DisplayName = "Tag Requirement"))
struct FDialogueRequirement_Tag : public FDialogueRequirement
{
	GENERATED_BODY()
 
	UPROPERTY(EditAnywhere, Category = "Requirement")
	FGameplayTag Tag;
	
	UPROPERTY(EditAnywhere, Category = "Requirement")
	bool bExactMatch = false;
 
	virtual bool IsMet(const FDialogueSystemContext& Context) const override;
	virtual FText GetDescription() const override;
};

USTRUCT(BlueprintType, meta = (DisplayName = "Tag With Value Requirement"))
struct FDialogueRequirement_TagWithValue : public FDialogueRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Requirement")
	FGameplayTag Tag;

	// Spelniony, gdy wartosc tagu >= Value
	UPROPERTY(EditAnywhere, Category = "Requirement")
	float Value = 1.f;

	// Przekazywane do IDialogueStateProvider::HasDialogueTagValue
	UPROPERTY(EditAnywhere, Category = "Requirement")
	bool bTotal = false;

	virtual bool IsMet(const FDialogueSystemContext& Context) const override;
	virtual FText GetDescription() const override;
};

USTRUCT(BlueprintType, meta = (DisplayName = "Tag Query Requirement"))
struct FDialogueRequirement_TagQuery : public FDialogueRequirement
{
	GENERATED_BODY()
 
	UPROPERTY(EditAnywhere, Category = "Requirement")
	FGameplayTagQuery Query;
 
	virtual bool IsMet(const FDialogueSystemContext& Context) const override;
	virtual FText GetDescription() const override;
};

USTRUCT(BlueprintType, meta = (DisplayName = "Custom (Blueprint) Requirement"))
struct FDialogueRequirement_Custom : public FDialogueRequirement
{
	GENERATED_BODY()
 
	UPROPERTY(EditAnywhere, Instanced, Category = "Requirement")
	TObjectPtr<UDialogueCondition> Condition = nullptr;
 
	virtual bool IsMet(const FDialogueSystemContext& Context) const override;
	virtual FText GetDescription() const override;
};

UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced, CollapseCategories)
class DIALOGUESYSTEM_API UDialogueCondition : public UObject
{
	GENERATED_BODY()
 
public:

	UFUNCTION(BlueprintNativeEvent, Category = "Dialogue")
	bool IsMet(const FDialogueSystemContext& Context) const;
	virtual bool IsMet_Implementation(const FDialogueSystemContext& Context) const { return true; }

	UFUNCTION(BlueprintNativeEvent, Category = "Dialogue")
	FText GetDescription() const;
	virtual FText GetDescription_Implementation() const;
};

namespace DialogueRequirements
{
	DIALOGUESYSTEM_API bool AllMet(const TArray<FInstancedStruct>& Requirements, const FDialogueSystemContext& Context);
	
	DIALOGUESYSTEM_API bool AnyMet(const TArray<FInstancedStruct>& Requirements, const FDialogueSystemContext& Context);

	// Opis pojedynczego wpisu (pusty wpis -> "(nie wybrano typu)"). Uzywane przez graf
	DIALOGUESYSTEM_API FText Describe(const FInstancedStruct& Requirement);
}
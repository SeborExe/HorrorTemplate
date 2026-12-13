// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "DialogueRequirements.h"
#include "Engine/DataAsset.h"
#include "StructUtils/InstancedStruct.h"
#include "DialogueAsset.generated.h"

class UDialogueAction;
class UEdGraph;
class USoundBase;

UENUM(BlueprintType)
enum class EDialogueFlow : uint8
{
	Continue UMETA(DisplayName = "Continue (next node)"),
	Choice UMETA(DisplayName = "Choice (player options)"),
	End UMETA(DisplayName = "End"),
};

UENUM(BlueprintType)
enum class EDialogueStartSelection : uint8
{
	FirstAvailable UMETA(DisplayName = "First Available"),
	RandomAvailable UMETA(DisplayName = "Random Available"),
};

UENUM(BlueprintType)
enum class EDialogueOptionState : uint8
{
	Available,
	Locked,
	Hidden,
};

// Kandydat na nastepny wezel (po Continue albo po wybraniu opcji). Kolejnosc na liscie
// NextNodes = priorytet (w grafie: od gory). Wybierany jest pierwszy dostepny.
USTRUCT(BlueprintType)
struct DIALOGUESYSTEM_API FDialogueBranch
{
	GENERATED_BODY()

	// Dokad prowadzi. None = wybranie tego kandydata konczy dialog
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Branch", meta = (GetOptions = "GetNodeIdOptions"))
	FName NodeId;

	// WSZYSTKIE musza byc spelnione
	UPROPERTY(EditAnywhere, Category = "Branch", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	// Jesli KTORYKOLWIEK jest spelniony - kandydat jest pomijany
	UPROPERTY(EditAnywhere, Category = "Branch", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	bool IsAvailable(const FDialogueSystemContext& Context) const;
	bool IsUnconditional() const { return Requirements.IsEmpty() && BlockingRequirements.IsEmpty(); }
};

USTRUCT(BlueprintType)
struct DIALOGUESYSTEM_API FDialogueOption
{
	GENERATED_BODY()
 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Option", meta = (MultiLine = true))
	FText Text;
 
	// Kandydaci po wybraniu opcji, w kolejnosci priorytetu. Wybierany jest pierwszy dostepny.
	// Pusta lista / zaden dostepny = wybranie opcji konczy dialog
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Option", meta = (TitleProperty = "NodeId"))
	TArray<FDialogueBranch> NextNodes;
 
	// WSZYSTKIE musza byc spelnione, zeby opcje mozna bylo wybrac
	UPROPERTY(EditAnywhere, Category = "Option|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;
 
	// Jesli KTORYKOLWIEK jest spelniony - opcja znika z listy
	UPROPERTY(EditAnywhere, Category = "Option|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;
 
	// Niespelnione Requirements: true = pokaz jako zablokowana, false = ukryj
	UPROPERTY(EditAnywhere, Category = "Option|Conditions")
	bool bShowWhenLocked = false;
	
	UPROPERTY(EditAnywhere, Instanced, Category = "Option|Actions")
	TArray<TObjectPtr<UDialogueAction>> Actions;
 
	EDialogueOptionState GetState(const FDialogueSystemContext& Context) const;
	
};

USTRUCT(BlueprintType)
struct DIALOGUESYSTEM_API FDialogueNode
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node")
	FName NodeId;
 
	// Puste = domyslny rozmowca (wlasciciel komponentu)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node")
	FText SpeakerName;
 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node", meta = (MultiLine = true))
	FText Text;

	// Nagrany glos kwestii (opcjonalny). Jest = widok moze dopasowac tempo tekstu do nagrania
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node")
	TObjectPtr<USoundBase> Voice;
 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow")
	EDialogueFlow Flow = EDialogueFlow::Continue;

	// Choice: sekundy na wybor (0 = bez limitu). Po czasie wybierana jest TimeoutOption
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (EditCondition = "Flow == EDialogueFlow::Choice", EditConditionHides, ClampMin = 0))
	float ChoiceTimeLimit = 0.f;

	// Choice: indeks w Options wybierany po uplywie ChoiceTimeLimit (z grafu: opcja z "On Timeout").
	// INDEX_NONE = koniec rozmowy (milczenie)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (EditCondition = "Flow == EDialogueFlow::Choice", EditConditionHides))
	int32 TimeoutOption = INDEX_NONE;
 
	// Kandydaci po Continue, w kolejnosci priorytetu. Wybierany jest pierwszy dostepny.
	// Pusta lista / zaden dostepny = dialog sie konczy
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (EditCondition = "Flow == EDialogueFlow::Continue",
		EditConditionHides, TitleProperty = "NodeId"))
	TArray<FDialogueBranch> NextNodes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow",
		meta = (EditCondition = "Flow == EDialogueFlow::Choice", EditConditionHides, TitleProperty = "Text"))
	TArray<FDialogueOption> Options;
	
	UPROPERTY(EditAnywhere, Category = "Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	// Jesli KTORYKOLWIEK jest spelniony - kwestia jest pomijana
	UPROPERTY(EditAnywhere, Category = "Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	bool IsAvailable(const FDialogueSystemContext& Context) const;
	bool IsUnconditional() const { return Requirements.IsEmpty() && BlockingRequirements.IsEmpty(); }
};

USTRUCT(BlueprintType)
struct DIALOGUESYSTEM_API FDialogueStartEntry
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (GetOptions = "GetNodeIdOptions"))
	FName NodeId;
 
	// WSZYSTKIE musza byc spelnione, zeby ten wezel mogl rozpoczac rozmowe
	UPROPERTY(EditAnywhere, Category = "Start", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;
 
	// Jesli KTORYKOLWIEK jest spelniony - ten start jest pomijany
	UPROPERTY(EditAnywhere, Category = "Start", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;
 
	bool IsAvailable(const FDialogueSystemContext& Context) const;
};

UCLASS(BlueprintType)
class DIALOGUESYSTEM_API UDialogueAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start")
	EDialogueStartSelection StartSelection = EDialogueStartSelection::FirstAvailable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Compiled (z grafu)", meta = (TitleProperty = "NodeId"))
	TArray<FDialogueStartEntry> StartingNodes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Compiled (z grafu)", meta = (TitleProperty = "{NodeId}: {Text}"))
	TArray<FDialogueNode> Nodes;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UEdGraph> EdGraph;
#endif
 
	const FDialogueNode* FindNode(FName NodeId) const;
 
	FName PickStartingNode(const FDialogueSystemContext& Context) const;

	// Pierwszy dostepny kandydat (FDialogueNode::NextNodes / FDialogueOption::NextNodes). NAME_None = koniec dialogu
	FName PickNextNode(const TArray<FDialogueBranch>& Candidates, const FDialogueSystemContext& Context) const;

	UFUNCTION()
	TArray<FString> GetNodeIdOptions() const;
 
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
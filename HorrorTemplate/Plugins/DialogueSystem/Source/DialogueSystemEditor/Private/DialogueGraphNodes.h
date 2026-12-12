#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"
#include "StructUtils/InstancedStruct.h"
#include "DialogueGraphNodes.generated.h"

class SGraphNode;
class UDialogueAction;
class UDialogueGraphNode_Line;
class USoundBase;

struct FDialogueGraphPins
{
	static const FName Category;
	static const FName In;
	static const FName Out;
};

/**
 * Bazowa klasa wezlow grafu dialogu.
 * Przeplyw: wejscie po lewej, wyjscie po prawej.
 */
UCLASS(Abstract)
class UDialogueGraphNode : public UEdGraphNode
{
	GENERATED_BODY()

public:
	// UEdGraphNode
	virtual TSharedPtr<SGraphNode> CreateVisualWidget() override;
	virtual FText GetPinDisplayName(const UEdGraphPin* Pin) const override { return FText::GetEmpty(); }
	virtual void AutowireNewNode(UEdGraphPin* FromPin) override;
	virtual bool CanDuplicateNode() const override { return true; }
	virtual bool CanUserDeleteNode() const override { return true; }

	UEdGraphPin* GetInputPin() const;
	UEdGraphPin* GetOutputPin() const;

	/** Wezly podpiete do wyjscia, posortowane wg pozycji (od gory, potem od lewej). */
	TArray<UDialogueGraphNode*> GetChildNodes() const;

	/** Wezly podpiete do wejscia. */
	TArray<UDialogueGraphNode*> GetParentNodes() const;

	/**
	 * Kandydaci na nastepna kwestie (dzieci typu Kwestia lub Warunek), posortowani od gory.
	 * Uzywane przez Kwestie (Continue) i Opcje - w grze wygrywa pierwszy dostepny.
	 */
	TArray<UDialogueGraphNode*> GetCandidateChildren() const;

	/** Czy wsrod kandydatow jest taki bez warunkow (ani na Warunku, ani na samej kwestii). */
	bool HasUnconditionalCandidate() const;

	/** Sortowanie wg pozycji w grafie - to jest kolejnosc startow i opcji w grze. */
	static void SortByPosition(TArray<UDialogueGraphNode*>& InOutNodes);

	// --- Dane dla widgetu wezla ---
	virtual FText GetHeaderText() const { return GetNodeTitle(ENodeTitleType::FullTitle); }
	virtual FText GetBodyText() const { return FText::GetEmpty(); }
	virtual FText GetDetailsText() const { return FText::GetEmpty(); }
	virtual FLinearColor GetBodyColor() const { return FLinearColor(0.08f, 0.08f, 0.08f); }

	/** Numer kolejnosci (1, 2, 3...) pokazywany na wezle. INDEX_NONE = nie pokazuj. */
	virtual int32 GetOrderNumber() const { return INDEX_NONE; }

protected:
	void CreateInputPin();
	void CreateOutputPin();
};

// ---------------------------------------------------------------------------

/** Kandydat na poczatek rozmowy. Kolejnosc (priorytet) = pozycja od gory. */
UCLASS(meta = (DisplayName = "Start"))
class UDialogueGraphNode_Start : public UDialogueGraphNode
{
	GENERATED_BODY()

public:
	/** Notatka dla designera, np. "Pierwsza wizyta". Nie trafia do gry. */
	UPROPERTY(EditAnywhere, Category = "Start")
	FString Label;

	/** WSZYSTKIE musza byc spelnione, zeby ten start mogl rozpoczac rozmowe. */
	UPROPERTY(EditAnywhere, Category = "Start", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	/** Jesli KTORYKOLWIEK jest spelniony - ten start jest pomijany. */
	UPROPERTY(EditAnywhere, Category = "Start", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetHeaderText() const override;
	virtual FText GetBodyText() const override;
	virtual FText GetDetailsText() const override;
	virtual FLinearColor GetBodyColor() const override;
	virtual int32 GetOrderNumber() const override;

	UDialogueGraphNode_Line* GetTargetLine() const;
};

// ---------------------------------------------------------------------------

/**
 * Kwestia wypowiadana przez rozmowce.
 *  - polaczona z opcjami               -> gracz wybiera (Choice)
 *  - polaczona z kwestiami / warunkami -> Continue: pierwszy dostepny kandydat od gory
 *  - bez polaczenia                    -> koniec rozmowy
 */
UCLASS(meta = (DisplayName = "Line"))
class UDialogueGraphNode_Line : public UDialogueGraphNode
{
	GENERATED_BODY()

public:
	/** Puste = domyslny rozmowca (wlasciciel komponentu). */
	UPROPERTY(EditAnywhere, Category = "Line")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, Category = "Line", meta = (MultiLine = true))
	FText Text;

	/** Nagrany glos kwestii (opcjonalny). */
	UPROPERTY(EditAnywhere, Category = "Line")
	TObjectPtr<USoundBase> Voice;

	/** Gdy kwestia prowadzi do opcji: sekundy na wybor (0 = bez limitu). Po czasie: opcja z "On Timeout", brak = koniec rozmowy. */
	UPROPERTY(EditAnywhere, Category = "Line", meta = (ClampMin = 0, Units = "s"))
	float ChoiceTimeLimit = 0.f;

	/** Nadawane automatycznie. Mozesz wpisac czytelna nazwe (np. do debugowania / zapisu stanu). */
	UPROPERTY(EditAnywhere, Category = "Line", AdvancedDisplay, meta = (DisplayName = "Node Id"))
	FName DialogueNodeId;

	/**
	 * Warunki wejscia w kwestie - sprawdzane zawsze, gdy jest kandydatem (start, Continue, po opcji).
	 * Niedostepna kwestia jest pomijana i wybierany jest nastepny kandydat od gory. WSZYSTKIE musza byc spelnione.
	 */
	UPROPERTY(EditAnywhere, Category = "Line|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	/** Jesli KTORYKOLWIEK jest spelniony - kwestia jest pomijana. */
	UPROPERTY(EditAnywhere, Category = "Line|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	virtual void AllocateDefaultPins() override;
	virtual void PostPasteNode() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetHeaderText() const override;
	virtual FText GetBodyText() const override;
	virtual FText GetDetailsText() const override;
	virtual FLinearColor GetBodyColor() const override;
	virtual int32 GetOrderNumber() const override;

	bool IsUnconditional() const { return Requirements.IsEmpty() && BlockingRequirements.IsEmpty(); }
	bool HasOptionChildren() const;

	/** Prowadzi do kwestii lub warunkow (Continue). */
	bool HasContinueChildren() const;
};

// ---------------------------------------------------------------------------

/**
 * Opcja do wyboru przez gracza. Kolejnosc w grze = pozycja od gory.
 * Po wybraniu: pierwszy dostepny kandydat (Kwestia / Warunek) od gory, brak = koniec rozmowy.
 */
UCLASS(meta = (DisplayName = "Option"))
class UDialogueGraphNode_Option : public UDialogueGraphNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Option", meta = (MultiLine = true))
	FText Text;

	/** WSZYSTKIE musza byc spelnione, zeby opcje mozna bylo wybrac. */
	UPROPERTY(EditAnywhere, Category = "Option|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	/** Jesli KTORYKOLWIEK jest spelniony - opcja znika z listy. */
	UPROPERTY(EditAnywhere, Category = "Option|Conditions", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	/** Niespelnione Requirements: true = pokaz jako zablokowana, false = ukryj. */
	UPROPERTY(EditAnywhere, Category = "Option|Conditions")
	bool bShowWhenLocked = false;

	/** Wybierana sama, gdy minie czas na wybor kwestii nad nia (Choice Time Limit), np. "[milczenie]". Jedna na kwestie. */
	UPROPERTY(EditAnywhere, Category = "Option", meta = (DisplayName = "On Timeout"))
	bool bTimeoutChoice = false;

	/** Wykonywane po wybraniu opcji, w kolejnosci z listy, przed przejsciem dalej. */
	UPROPERTY(EditAnywhere, Instanced, Category = "Option|Actions")
	TArray<TObjectPtr<UDialogueAction>> Actions;

	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetBodyText() const override;
	virtual FText GetDetailsText() const override;
	virtual FLinearColor GetBodyColor() const override;
	virtual int32 GetOrderNumber() const override;
};

// ---------------------------------------------------------------------------

/**
 * Warunkowe przejscie: Kwestia / Opcja -> [Warunek] -> Kwestia.
 * Kwestia i Opcja moga prowadzic do kilku warunkow (i/lub kwestii bezposrednio) - w grze
 * wybierany jest pierwszy dostepny od gory. Warunek bez podpietej kwestii = koniec rozmowy.
 */
UCLASS(meta = (DisplayName = "Branch"))
class UDialogueGraphNode_Branch : public UDialogueGraphNode
{
	GENERATED_BODY()

public:
	/** Notatka dla designera, np. "Zna sekret". Nie trafia do gry. */
	UPROPERTY(EditAnywhere, Category = "Branch")
	FString Label;

	/** WSZYSTKIE musza byc spelnione, zeby przejsc ta galezia. */
	UPROPERTY(EditAnywhere, Category = "Branch", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	/** Jesli KTORYKOLWIEK jest spelniony - galaz jest pomijana. */
	UPROPERTY(EditAnywhere, Category = "Branch", meta = (BaseStruct = "/Script/DialogueSystem.DialogueRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> BlockingRequirements;

	virtual void AllocateDefaultPins() override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FText GetHeaderText() const override;
	virtual FText GetBodyText() const override;
	virtual FText GetDetailsText() const override;
	virtual FLinearColor GetBodyColor() const override;
	virtual int32 GetOrderNumber() const override;

	bool IsUnconditional() const { return Requirements.IsEmpty() && BlockingRequirements.IsEmpty(); }

	/** Brak warunkow zarowno na Warunku, jak i na kwestii docelowej. */
	bool IsPathUnconditional() const;

	UDialogueGraphNode_Line* GetTargetLine() const;
};
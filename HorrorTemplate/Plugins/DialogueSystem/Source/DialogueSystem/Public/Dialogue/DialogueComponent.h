// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "DialogueAsset.h"
#include "DialogueRequirements.h"
#include "Components/ActorComponent.h"
#include "DialogueComponent.generated.h"

class UDialogueAsset;
class APlayerController;
class USoundBase;

// To, co UI dostaje do wyswietlenia dla jednej opcji
USTRUCT(BlueprintType)
struct FDialogueOptionView
{
	GENERATED_BODY()
	
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	int32 OptionIndex = INDEX_NONE;
 
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	FText Text;
	
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
	bool bLocked = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDialogueStartedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDialogueEndedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDialogueNodeEnteredSignature, const FDialogueNode&, Node, const TArray<FDialogueOptionView>&, Options);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDialogueOptionSelectedSignature, FName, NodeId, int32, OptionIndex);

UCLASS(ClassGroup = (Dialogue), meta = (BlueprintSpawnableComponent), BlueprintType)
class DIALOGUESYSTEM_API UDialogueComponent : public UActorComponent
{
	GENERATED_BODY()
	
public:
	
	UDialogueComponent();
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (Categories = "Dialog"))
	TObjectPtr<UDialogueAsset> Dialogue;

	// --- prezentacja (czyta ja widok / gra, logika dialogu jej nie uzywa)

	// Imie rozmowcy pokazywane, gdy kwestia nie ma wlasnego SpeakerName
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Presentation")
	FText SpeakerName;

	// Krotki dzwiek "belkotu" odtwarzany co kilka liter, gdy kwestia nie ma nagranego glosu (pusty = cisza)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Presentation")
	TObjectPtr<USoundBase> BabbleSound;

	// Losowa wysokosc belkotu (min, max) - nizsza = grubszy glos
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Presentation")
	FVector2D BabblePitchRange = FVector2D(0.9, 1.1);

	// true = kamera gracza patrzy na rozmowce (osoba obok). false = rozmowa bez twarzy (telefon, radio)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Presentation")
	bool bFaceSpeaker = true;

	// Socket siatki szkieletowej, na ktory patrzy kamera i skad leci glos (brak = oczy / srodek aktora)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Presentation")
	FName LookAtSocket = TEXT("head");

	// Imie do pokazania dla kwestii: jej SpeakerName, a gdy puste - SpeakerName komponentu
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	FText GetSpeakerNameFor(const FDialogueNode& Node) const;
	
	// Rozpoczyna rozmowe. Zwykle wolane przez UDialogueFunctionLibrary::BeginDialogue,
	// ktore dodatkowo pokazuje widget. PlayerController moze byc null.
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool StartDialogue(APlayerController* PlayerController);
	
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void Continue();
 
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool SelectOption(int32 OptionIndex);
 
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	void EndDialogue();
 
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool IsInDialogue() const { return ActiveDialogue != nullptr; }
	
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool WillEndOnContinue() const;
 
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	bool GetCurrentNode(FDialogueNode& OutNode) const;
 
	UFUNCTION(BlueprintPure, Category = "Dialogue")
	const TArray<FDialogueOptionView>& GetCurrentOptions() const { return CurrentOptions; }
 
	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FDialogueStartedSignature OnDialogueStarted;
 
	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FDialogueNodeEnteredSignature OnNodeEntered;
	
	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FDialogueOptionSelectedSignature OnOptionSelected;
 
	UPROPERTY(BlueprintAssignable, Category = "Dialogue")
	FDialogueEndedSignature OnDialogueEnded;
	
protected:
	
	virtual void BeginPlay() override;
	
private:
	
	void EnterNode(FName NodeId);
	FDialogueSystemContext MakeContext() const;
	const FDialogueNode* FindCurrentNode() const;
	bool HasSelectableOption() const;
 
	UPROPERTY(Transient)
	TObjectPtr<UDialogueAsset> ActiveDialogue;
 
	TWeakObjectPtr<AActor> ActivePlayer;
	TWeakObjectPtr<APlayerController> ActivePC;
	FName CurrentNodeId;
	TArray<FDialogueOptionView> CurrentOptions;
};

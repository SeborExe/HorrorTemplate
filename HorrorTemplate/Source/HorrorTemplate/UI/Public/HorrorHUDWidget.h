// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ItemTypes.h"
#include "QuestSystemTypes.h"
#include "HorrorHUDWidget.generated.h"

class AItemBase;
class UInventoryComponent;
class UInteractionComponent;
class UQuestManagerComponent;

/**
 *  Base HUD widget for the horror game. Spawned by AHorrorMainPlayerController.
 *  Listens to the inventory (on the controller) and the interaction component (on
 *  the possessed pawn) and forwards everything to Blueprint events, so the layout
 *  lives entirely in a WBP_ subclass:
 *   - Interaction Prompt Changed  - show / hide "E: Flashlight", "E: Open", "Locked"
 *   - Inspection Changed          - enter / leave item inspection ("E: Take", "Esc: Put back")
 *   - Inventory Changed           - rebuild an item list
 *   - Equipped Changed            - update hand slot icons
 *   - Quests Changed              - rebuild the task list from the quest log
 *   - Show / Hide Scene Text      - a line over the screen during scenes ("3:00 AM"), drawn above fades
 */
UCLASS(abstract)
class HORRORTEMPLATE_API UHorrorHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	/** Inventory being displayed */
	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> Inventory;

	/** Interaction component of the currently possessed pawn */
	UPROPERTY(Transient)
	TObjectPtr<UInteractionComponent> Interaction;

	/** Quest log being displayed (lives on the controller) */
	UPROPERTY(Transient)
	TObjectPtr<UQuestManagerComponent> QuestManager;

public:

	/** Binds to an inventory and pushes its current state to Blueprint. Call once after creation */
	void SetupInventory(UInventoryComponent* InInventory);

	/** Binds to a pawn's interaction component, unbinding the previous one. Call on every possess (null on unpossess) */
	void SetupInteraction(UInteractionComponent* InInteraction);

	/** Binds to a quest log and pushes its active quests to Blueprint. Call once after creation */
	void SetupQuests(UQuestManagerComponent* InQuestManager);

	/** Shows a line of scene text (USceneControlComponent, Time Skip) */
	void ShowSceneText(const FText& Text) { BP_ShowSceneText(Text); }

	/** Hides the scene text */
	void HideSceneText() { BP_HideSceneText(); }

protected:

	/** Unbinds from everything */
	virtual void NativeDestruct() override;

	/** Works out the current prompt from the interaction component and sends it to Blueprint */
	void RefreshPrompt();

	UFUNCTION()
	void HandleFocusedItemChanged(AItemBase* Item);

	UFUNCTION()
	void HandleFocusedInteractableChanged(AActor* Interactable);

	UFUNCTION()
	void HandleInspectStateChanged(bool bInspecting);

	UFUNCTION()
	void HandleInventoryChanged();

	UFUNCTION()
	void HandleEquippedChanged(EItemEquipHand Hand, AItemBase* Item);

	UFUNCTION()
	void HandleQuestDataChanged();

	/**
	 *  Show or hide the interaction prompt. Text is the item's display name when
	 *  bIsItem is true, otherwise the interactable's GetInteractionText (e.g. "Open").
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Interaction Prompt Changed"))
	void BP_InteractionPromptChanged(bool bVisible, const FText& Text, bool bIsItem);

	/** Inspection started (Item set) or ended (Item null). bCanPickUp tells whether "Take" should be offered */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Inspection Changed"))
	void BP_InspectionChanged(bool bInspecting, AItemBase* Item, bool bCanPickUp);

	/** The held item list changed */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Inventory Changed"))
	void BP_InventoryChanged(const TArray<AItemBase*>& Items);

	/** A hand slot changed. Item is null when the hand was emptied */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Equipped Changed"))
	void BP_EquippedChanged(EItemEquipHand Hand, AItemBase* Item);

	/**
	 *  Something in the quest log changed (fired once per change, not per objective).
	 *  ActiveQuests holds title, current step and objectives with "x / N" progress -
	 *  Get Objective Progress Text turns an objective into "3 / 5"
	 */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Quests Changed"))
	void BP_QuestsChanged(const TArray<FQuestView>& ActiveQuests);

	/** Show a line of text over the screen (time skip "3:00 AM", chapter title). Fades / animations are up to the widget */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Show Scene Text"))
	void BP_ShowSceneText(const FText& Text);

	/** Hide the scene text */
	UFUNCTION(BlueprintImplementableEvent, Category="HUD", meta = (DisplayName = "Hide Scene Text"))
	void BP_HideSceneText();
};

// Copyright Epic Games, Inc. All Rights Reserved.


#include "InteractiveObject.h"
#include "InventoryComponent.h"
#include "ItemBase.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/PlayerController.h"
#include "HorrorGameplayTags.h"
#include "QuestFunctionLibrary.h"

AInteractiveObject::AInteractiveObject()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AInteractiveObject::BeginPlay()
{
	Super::BeginPlay();

	// cache the outline components once instead of searching on every focus change
	TInlineComponentArray<UPrimitiveComponent*> Primitives;
	GetComponents(Primitives);

	HighlightComponents.Reset(Primitives.Num());

	for (UPrimitiveComponent* Primitive : Primitives)
	{
		Primitive->SetCustomDepthStencilValue(HighlightStencilValue);
		Primitive->SetRenderCustomDepth(false);
		HighlightComponents.Add(Primitive);
	}
}

void AInteractiveObject::OnInteract_Implementation(APlayerController* InteractingController)
{
	if (IsLocked())
	{
		// the inventory lives on the player controller; this is a key press, not a hot path
		UInventoryComponent* Inventory = InteractingController ? InteractingController->FindComponentByClass<UInventoryComponent>() : nullptr;
		AItemBase* RequiredItem = Inventory ? Inventory->FindItemWithTag(RequiredItemTag) : nullptr;

		if (!RequiredItem)
		{
			BP_OnInteractDenied(InteractingController);
			ReportQuestEvent(HorrorTags::Event_Interact_Denied, InteractingController);
			return;
		}

		if (bConsumeRequiredItem)
		{
			Inventory->RemoveItemActor(RequiredItem);
		}

		if (bStayUnlocked)
		{
			bUnlocked = true;
			BP_OnUnlocked(InteractingController);
			ReportQuestEvent(HorrorTags::Event_Interact_Unlocked, InteractingController, RequiredItemTag);
		}
	}

	PerformInteract(InteractingController);

	// reported after the behaviour ran, so the quest sees e.g. an already opened door
	ReportQuestEvent(HorrorTags::Event_Interact_Used, InteractingController);
}

void AInteractiveObject::PerformInteract(APlayerController* InteractingController)
{
	BP_OnInteracted(InteractingController);
}

void AInteractiveObject::Unlock()
{
	if (bUnlocked)
	{
		return;
	}

	bUnlocked = true;
	BP_OnUnlocked(nullptr);
	ReportQuestEvent(HorrorTags::Event_Interact_Unlocked, nullptr, RequiredItemTag);
}

void AInteractiveObject::OnSaveDataLoaded_Implementation()
{
	BP_OnStateRestored();
}

void AInteractiveObject::ReportQuestEvent(const FGameplayTag& EventTag, AActor* InstigatorActor, const FGameplayTag& ExtraContext) const
{
	FQuestEvent Event(EventTag);

	if (InteractableTag.IsValid())
	{
		Event.ContextTags.AddTag(InteractableTag);
	}

	if (ExtraContext.IsValid())
	{
		Event.ContextTags.AddTag(ExtraContext);
	}

	// the instigator picks the player's quest log; null falls back to the first local player
	Event.Instigator = InstigatorActor;
	UQuestFunctionLibrary::ReportEvent(this, Event);
}

void AInteractiveObject::SetInteractionHighlight_Implementation(bool bHighlighted)
{
	for (UPrimitiveComponent* Primitive : HighlightComponents)
	{
		if (Primitive)
		{
			Primitive->SetRenderCustomDepth(bHighlighted);
		}
	}

	BP_OnHighlightChanged(bHighlighted);
}

FText AInteractiveObject::GetInteractionText_Implementation() const
{
	if (IsLocked() && !LockedText.IsEmpty())
	{
		return LockedText;
	}

	return InteractionText;
}

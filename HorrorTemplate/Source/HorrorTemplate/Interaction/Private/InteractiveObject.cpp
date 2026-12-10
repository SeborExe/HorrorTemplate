// Copyright Epic Games, Inc. All Rights Reserved.


#include "InteractiveObject.h"
#include "InventoryComponent.h"
#include "ItemBase.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HorrorGameplayTags.h"
#include "QuestFunctionLibrary.h"
#include "MonologueComponent.h"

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
	if (IsInteractionRefused(InteractingController))
	{
		HandleInteractionDenied(InteractingController);
		return;
	}

	if (IsLocked())
	{
		AItemBase* RequiredItem = FindRequiredItem(InteractingController);

		if (!RequiredItem)
		{
			HandleInteractionDenied(InteractingController);
			return;
		}

		if (bConsumeRequiredItem)
		{
			if (UInventoryComponent* Inventory = InteractingController->FindComponentByClass<UInventoryComponent>())
			{
				Inventory->RemoveItemActor(RequiredItem);
			}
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

	if (UseComment.IsSet())
	{
		UHorrorMonologueLibrary::PlayComment(this, UseComment, EMonologuePlayMode::IfSilent);
	}
}

void AInteractiveObject::PerformInteract(APlayerController* InteractingController)
{
	BP_OnInteracted(InteractingController);
}

void AInteractiveObject::HandleInteractionDenied(APlayerController* InteractingController)
{
	BP_OnInteractDenied(InteractingController);
	ReportQuestEvent(HorrorTags::Event_Interact_Denied, InteractingController);

	if (DeniedComment.IsSet())
	{
		UHorrorMonologueLibrary::PlayComment(this, DeniedComment, EMonologuePlayMode::IfSilent);
	}
}

AItemBase* AInteractiveObject::FindRequiredItem(const APlayerController* PlayerController) const
{
	if (!RequiredItemTag.IsValid() || !PlayerController)
	{
		return nullptr;
	}

	// the inventory lives on the player controller; called on a key press or a focus change, not per frame
	const UInventoryComponent* Inventory = PlayerController->FindComponentByClass<UInventoryComponent>();
	return Inventory ? Inventory->FindItemWithTag(RequiredItemTag) : nullptr;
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
	if (!IsLocked())
	{
		return InteractionText;
	}

	// the prompt has no viewer parameter; single player, so the viewer is the first local player.
	// Asked when focus changes and after each use, so picking up the key updates it the next time the door is focused
	if (!UseItemText.IsEmpty())
	{
		const UWorld* World = GetWorld();
		if (World && FindRequiredItem(World->GetFirstPlayerController()))
		{
			return UseItemText;
		}
	}

	return LockedText.IsEmpty() ? InteractionText : LockedText;
}

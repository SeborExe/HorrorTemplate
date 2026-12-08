// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPlayerPawn.h"
#include "InteractionComponent.h"
#include "HeadBobComponent.h"
#include "FearComponent.h"
#include "InventoryComponent.h"
#include "JournalComponent.h"
#include "HorrorMainPlayerController.h"
#include "HorrorPlayerAnimInstance.h"
#include "ItemBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HorrorTemplate.h"

AHorrorPlayerPawn::AHorrorPlayerPawn()
{
	// movement is driven by input events and the character movement component's
	// own tick, so the pawn actor itself doesn't need to tick
	PrimaryActorTick.bCanEverTick = false;

	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));
	HeadBob = CreateDefaultSubobject<UHeadBobComponent>(TEXT("HeadBob"));
	Fear = CreateDefaultSubobject<UFearComponent>(TEXT("Fear"));
}

void AHorrorPlayerPawn::BeginPlay()
{
	Super::BeginPlay();

	// start out walking
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
	}
}

void AHorrorPlayerPawn::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	UnbindInventory();

	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	UInventoryComponent* NewInventory = PlayerController ? PlayerController->GetInventory() : nullptr;

	if (!NewInventory)
	{
		return;
	}

	BoundInventory = NewInventory;
	NewInventory->OnEquippedChanged.AddDynamic(this, &AHorrorPlayerPawn::HandleEquippedChanged);

	// push the current hands; the controller re-broadcasts them again once the items are attached
	if (NewInventory->IsTwoHandedEquipped())
	{
		HandleEquippedChanged(EItemEquipHand::Any, NewInventory->GetEquippedItem(EItemEquipHand::Right));
	}
	else
	{
		HandleEquippedChanged(EItemEquipHand::Right, NewInventory->GetEquippedItem(EItemEquipHand::Right));
		HandleEquippedChanged(EItemEquipHand::Left, NewInventory->GetEquippedItem(EItemEquipHand::Left));
	}
}

void AHorrorPlayerPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindInventory();

	Super::EndPlay(EndPlayReason);
}

void AHorrorPlayerPawn::HandleEquippedChanged(EItemEquipHand Hand, AItemBase* Item)
{
	for (const USkeletalMeshComponent* MeshComp : { GetFirstPersonMesh(), GetMesh() })
	{
		if (UHorrorPlayerAnimInstance* AnimInstance = MeshComp ? Cast<UHorrorPlayerAnimInstance>(MeshComp->GetAnimInstance()) : nullptr)
		{
			AnimInstance->SetHandItem(Hand, Item);
		}
	}
}

void AHorrorPlayerPawn::UnbindInventory()
{
	if (UInventoryComponent* OldInventory = BoundInventory.Get())
	{
		OldInventory->OnEquippedChanged.RemoveDynamic(this, &AHorrorPlayerPawn::HandleEquippedChanged);
	}

	BoundInventory.Reset();

	for (const USkeletalMeshComponent* MeshComp : { GetFirstPersonMesh(), GetMesh() })
	{
		if (UHorrorPlayerAnimInstance* AnimInstance = MeshComp ? Cast<UHorrorPlayerAnimInstance>(MeshComp->GetAnimInstance()) : nullptr)
		{
			AnimInstance->ClearHandItems();
		}
	}
}

void AHorrorPlayerPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// AHorrorTemplateCharacter binds move / look / jump through Enhanced Input.
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// hold to sprint
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoStartSprint);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoStopSprint);

		// item interaction
		if (UInteractionComponent* InteractionComp = Interaction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, InteractionComp, &UInteractionComponent::Interact);
			// release ends a hold (doors: short press = open / close, hold = ease it open)
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Completed, InteractionComp, &UInteractionComponent::StopInteract);
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Canceled, InteractionComp, &UInteractionComponent::StopInteract);
		}

		// Esc: journal, then reading, then inspection
		EnhancedInputComponent->BindAction(CancelAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoCancel);
		// optional: a pawn Blueprint made before the journal has no Journal Action yet
		if (JournalAction)
		{
			EnhancedInputComponent->BindAction(JournalAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoToggleJournal);
		}

		// hand item use
		EnhancedInputComponent->BindAction(UseLeftAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoUseLeftHand);
		EnhancedInputComponent->BindAction(UseRightAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoUseRightHand);
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("'%s' failed to find an Enhanced Input Component. Sprint input will not work."), *GetNameSafe(this));
	}
}

void AHorrorPlayerPawn::DoAim(float Yaw, float Pitch)
{
	// while inspecting an item, look input spins the item instead of the player
	if (Interaction && Interaction->IsInspecting())
	{
		Interaction->AddInspectRotation(Yaw, Pitch);
		return;
	}

	Super::DoAim(Yaw, Pitch);
}

void AHorrorPlayerPawn::DoMove(float Right, float Forward)
{
	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	Super::DoMove(Right, Forward);
}

void AHorrorPlayerPawn::DoJumpStart()
{
	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	// movement locked (forced look, scripted scene): no jumping either
	if (IsMoveInputIgnored())
	{
		return;
	}

	Super::DoJumpStart();
}

void AHorrorPlayerPawn::DoStartSprint()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = SprintSpeed;
	}
}

void AHorrorPlayerPawn::DoStopSprint()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
	}
}

void AHorrorPlayerPawn::DoUseLeftHand()
{
	// reading a note: LMB = previous page
	if (Interaction && Interaction->IsReading())
	{
		Interaction->TurnPage(-1);
		return;
	}

	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController()))
	{
		// clicks in the journal must not toggle the flashlight
		const UJournalComponent* Journal = PlayerController->GetJournal();
		if (Journal && Journal->IsJournalOpen())
		{
			return;
		}

		if (UInventoryComponent* PlayerInventory = PlayerController->GetInventory())
		{
			PlayerInventory->UseHandItem(EItemEquipHand::Left);
		}
	}
}

void AHorrorPlayerPawn::DoUseRightHand()
{
	// reading a note: RMB = next page
	if (Interaction && Interaction->IsReading())
	{
		Interaction->TurnPage(1);
		return;
	}

	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController()))
	{
		// clicks in the journal must not toggle the flashlight
		const UJournalComponent* Journal = PlayerController->GetJournal();
		if (Journal && Journal->IsJournalOpen())
		{
			return;
		}

		if (UInventoryComponent* PlayerInventory = PlayerController->GetInventory())
		{
			PlayerInventory->UseHandItem(EItemEquipHand::Right);
		}
	}
}

void AHorrorPlayerPawn::DoCancel()
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	UJournalComponent* Journal = PlayerController ? PlayerController->GetJournal() : nullptr;

	if (Journal && Journal->IsJournalOpen())
	{
		Journal->CloseJournal();
		return;
	}

	// reading -> back to inspecting; inspecting -> put the item back
	if (Interaction)
	{
		Interaction->CancelInspect();
	}
}

void AHorrorPlayerPawn::DoToggleJournal()
{
	if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController()))
	{
		if (UJournalComponent* Journal = PlayerController->GetJournal())
		{
			Journal->ToggleJournal();
		}
	}
}

FSaveKitPolicy AHorrorPlayerPawn::GetSavePolicy_Implementation() const
{
	// spawned by the game mode, so it needs a fixed id instead of being respawned
	FSaveKitPolicy Policy;
	Policy.Id = TEXT("PlayerPawn");
	Policy.Scope = ESaveKitScope::Global;
	Policy.bSaveTransform = true;
	Policy.bRestoreTransformOnlyOnLoad = true;
	return Policy;
}

// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPlayerPawn.h"
#include "InteractionComponent.h"
#include "HeadBobComponent.h"
#include "FearComponent.h"
#include "FocusZoomComponent.h"
#include "HidingComponent.h"
#include "FuseBox.h"
#include "InventoryComponent.h"
#include "JournalComponent.h"
#include "HorrorMainPlayerController.h"
#include "HorrorPlayerAnimInstance.h"
#include "HorrorPhoneComponent.h"
#include "HorrorSettings.h"
#include "ItemBase.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HorrorTemplate.h"

AHorrorPlayerPawn::AHorrorPlayerPawn()
{
	// movement is driven by input events and the character movement component's
	// own tick, so the pawn actor itself doesn't need to tick
	PrimaryActorTick.bCanEverTick = false;

	// crouching: capsule 96 -> 55 half height, slow sneaking. Edit both on the Character Movement component
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
		Movement->SetCrouchedHalfHeight(55.0f);
		Movement->MaxWalkSpeedCrouched = 90.0f;
	}

	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));
	HeadBob = CreateDefaultSubobject<UHeadBobComponent>(TEXT("HeadBob"));
	Fear = CreateDefaultSubobject<UFearComponent>(TEXT("Fear"));
	FocusZoom = CreateDefaultSubobject<UFocusZoomComponent>(TEXT("FocusZoom"));
	Hiding = CreateDefaultSubobject<UHidingComponent>(TEXT("Hiding"));
}

void AHorrorPlayerPawn::BeginPlay()
{
	Super::BeginPlay();

	// start out walking
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = WalkSpeed;
	}

	// the player's options (FOV, look speed, head bob...): at level start the pawn is possessed before its
	// components' BeginPlay, which would take the camera's own FOV back, so they are applied again here
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (PlayerController->IsLocalController())
		{
			if (UHorrorSettingsSubsystem* SettingsSubsystem = UHorrorSettingsSubsystem::Get(this))
			{
				SettingsSubsystem->ApplyToPlayer(PlayerController);
			}
		}
	}
}

void AHorrorPlayerPawn::SetLookSettings(float Sensitivity, bool bInvert)
{
	LookSensitivity = FMath::Max(Sensitivity, 0.05f);
	bInvertLookY = bInvert;
}

void AHorrorPlayerPawn::SetToggleCrouch(bool bToggle)
{
	if (bToggleCrouch == bToggle)
	{
		return;
	}

	bToggleCrouch = bToggle;

	// a held crouch has no key down any more after the switch
	if (!bToggleCrouch && bIsCrouched)
	{
		SetCrouching(false);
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

		// item interaction (and leaving a hiding spot); release ends a hold (doors: short press = open / close, hold = ease it open)
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoInteractPressed);
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoInteractReleased);
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoInteractReleased);

		// Esc: journal, then reading, then inspection
		EnhancedInputComponent->BindAction(CancelAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoCancel);
		// optional: a pawn Blueprint made before the journal has no Journal Action yet
		if (JournalAction)
		{
			EnhancedInputComponent->BindAction(JournalAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoToggleJournal);
		}

		// Q: take a closer look while held
		if (ZoomAction)
		{
			EnhancedInputComponent->BindAction(ZoomAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoZoomPressed);
			EnhancedInputComponent->BindAction(ZoomAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoZoomReleased);
			EnhancedInputComponent->BindAction(ZoomAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoZoomReleased);
		}

		// crouch: hold, or toggle with bToggleCrouch
		if (CrouchAction)
		{
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoCrouchPressed);
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoCrouchReleased);
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoCrouchReleased);
		}

		// G: tap drops, hold throws
		if (DropAction)
		{
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoDropPressed);
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoDropReleased);
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoDropReleased);
		}

		// hand item use
		EnhancedInputComponent->BindAction(UseLeftAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoUseLeftHand);
		EnhancedInputComponent->BindAction(UseLeftAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoUseLeftReleased);
		EnhancedInputComponent->BindAction(UseLeftAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoUseLeftReleased);
		EnhancedInputComponent->BindAction(UseRightAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoUseRightHand);

		// TAB: the phone (press = out / switch mode, hold = away)
		if (PhoneAction)
		{
			EnhancedInputComponent->BindAction(PhoneAction, ETriggerEvent::Started, this, &AHorrorPlayerPawn::DoPhonePressed);
			EnhancedInputComponent->BindAction(PhoneAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoPhoneReleased);
			EnhancedInputComponent->BindAction(PhoneAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoPhoneReleased);
		}

		// arrows / wheel in the phone UI
		if (PhoneNavigateAction)
		{
			EnhancedInputComponent->BindAction(PhoneNavigateAction, ETriggerEvent::Triggered, this, &AHorrorPlayerPawn::DoPhoneNavigate);
			EnhancedInputComponent->BindAction(PhoneNavigateAction, ETriggerEvent::Completed, this, &AHorrorPlayerPawn::DoPhoneNavigateReleased);
			EnhancedInputComponent->BindAction(PhoneNavigateAction, ETriggerEvent::Canceled, this, &AHorrorPlayerPawn::DoPhoneNavigateReleased);
		}
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("'%s' failed to find an Enhanced Input Component. Sprint input will not work."), *GetNameSafe(this));
	}
}

AFuseBox* AHorrorPlayerPawn::GetFuseMinigame() const
{
	return FuseMinigame.Get();
}

void AHorrorPlayerPawn::SetFuseMinigame(AFuseBox* Box)
{
	FuseMinigame = Box;

	// stop a zoom that was held when the view moved to the box
	if (Box && FocusZoom)
	{
		FocusZoom->SetZooming(false);
	}
}

void AHorrorPlayerPawn::DoInteractPressed()
{
	// at a fuse box: E flips the aimed switch
	if (AFuseBox* Box = GetFuseMinigame())
	{
		Box->FlipAimedSwitch();
		return;
	}

	// phone UI open: E selects
	UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		PhoneComp->Select();
		return;
	}

	// in a hiding spot, E gets out
	if (Hiding && Hiding->IsBusy())
	{
		Hiding->ExitSpot();
		return;
	}

	if (Interaction)
	{
		Interaction->Interact();
	}
}

void AHorrorPlayerPawn::DoInteractReleased()
{
	if (Interaction)
	{
		Interaction->StopInteract();
	}
}

void AHorrorPlayerPawn::DoUseLeftReleased()
{
	if (Hiding)
	{
		Hiding->SetPeeking(false);
	}

	if (Interaction)
	{
		Interaction->SetInspectDragging(false);
	}
}

void AHorrorPlayerPawn::DoJumpEnd()
{
	if (Hiding)
	{
		Hiding->SetHoldingBreath(false);
	}

	Super::DoJumpEnd();
}

void AHorrorPlayerPawn::DoAim(float Yaw, float Pitch)
{
	// flying in / out of a hiding spot: the view is scripted
	if (Hiding && Hiding->IsTransitioning())
	{
		return;
	}

	// looking at the phone: the view stays put (not through the phone camera)
	const UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen() && !PhoneComp->IsLookFree())
	{
		return;
	}

	// while inspecting an item, look input spins the item instead of the player (while LMB is held, see SetInspectDragging)
	if (Interaction && Interaction->IsInspecting())
	{
		Interaction->AddInspectRotation(Yaw * LookSensitivity, Pitch * LookSensitivity);
		return;
	}

	// zoomed in: slower look, so aiming feels the same
	const float LookScale = (FocusZoom ? FocusZoom->GetLookScale() : 1.0f) * LookSensitivity * (PhoneComp ? PhoneComp->GetLookScale() : 1.0f);
	const float PitchSign = bInvertLookY ? -1.0f : 1.0f;
	Super::DoAim(Yaw * LookScale, Pitch * LookScale * PitchSign);
}

void AHorrorPlayerPawn::DoMove(float Right, float Forward)
{
	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	// phone UI open: slow walk, no sprint
	const UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		if (Movement && Movement->MaxWalkSpeed > WalkSpeed)
		{
			Movement->MaxWalkSpeed = WalkSpeed;
		}

		const float MoveScale = PhoneComp->GetUseMoveScale();
		Super::DoMove(Right * MoveScale, Forward * MoveScale);
		return;
	}

	Super::DoMove(Right, Forward);
}

void AHorrorPlayerPawn::DoJumpStart()
{
	// hiding: Space holds the breath
	if (Hiding && Hiding->IsBusy())
	{
		Hiding->SetHoldingBreath(true);
		return;
	}

	if (Interaction && Interaction->IsInspecting())
	{
		return;
	}

	// movement locked (forced look, scripted scene): no jumping either
	if (IsMoveInputIgnored())
	{
		return;
	}

	// jump while crouched = stand up
	if (bIsCrouched)
	{
		SetCrouching(false);
		return;
	}

	Super::DoJumpStart();
}

void AHorrorPlayerPawn::DoStartSprint()
{
	// no running while looking at the phone
	const UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		return;
	}

	// sprinting stands up
	if (bIsCrouched || (GetCharacterMovement() && GetCharacterMovement()->bWantsToCrouch))
	{
		SetCrouching(false);
	}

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
	// at a fuse box: LMB flips the aimed switch
	if (AFuseBox* Box = GetFuseMinigame())
	{
		Box->FlipAimedSwitch();
		return;
	}

	// hiding: LMB peeks through the gap
	if (Hiding && Hiding->IsBusy())
	{
		Hiding->SetPeeking(true);
		return;
	}

	// phone UI open: LMB selects
	UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		PhoneComp->Select();
		return;
	}

	// reading a note: LMB = previous page
	if (Interaction && Interaction->IsReading())
	{
		Interaction->TurnPage(-1);
		return;
	}

	// inspecting: hold LMB and move the mouse to turn the item
	if (Interaction && Interaction->IsInspecting())
	{
		Interaction->SetInspectDragging(true);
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
	if ((Hiding && Hiding->IsBusy()) || GetFuseMinigame())
	{
		return;
	}

	// the phone is the right hand's item while it is out: RMB = back in the UI, LED on / off as a flashlight
	UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		PhoneComp->Back();
		return;
	}
	if (PhoneComp && PhoneComp->IsTorch())
	{
		PhoneComp->ToggleFlashlight();
		return;
	}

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
	// at a fuse box: Esc steps back (no pause)
	if (AFuseBox* Box = GetFuseMinigame())
	{
		Box->ExitMinigame();
		return;
	}

	AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	UJournalComponent* Journal = PlayerController ? PlayerController->GetJournal() : nullptr;

	if (Journal && Journal->IsJournalOpen())
	{
		Journal->CloseJournal();
		return;
	}

	// phone UI open: Esc = back
	UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (PhoneComp && PhoneComp->IsUIOpen())
	{
		PhoneComp->Back();
		return;
	}

	// reading -> back to inspecting; inspecting -> put the item back
	if (Interaction && (Interaction->IsInspecting() || Interaction->IsReading()))
	{
		Interaction->CancelInspect();
		return;
	}

	// otherwise the pause menu (also in a hiding spot: E gets out of it)
	if (PlayerController)
	{
		PlayerController->OpenPauseMenu();
	}
}

void AHorrorPlayerPawn::DoToggleJournal()
{
	if (GetFuseMinigame())
	{
		return;
	}

	if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController()))
	{
		if (UJournalComponent* Journal = PlayerController->GetJournal())
		{
			Journal->ToggleJournal();
		}
	}
}

void AHorrorPlayerPawn::DoZoomPressed()
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	const UJournalComponent* Journal = PlayerController ? PlayerController->GetJournal() : nullptr;

	const UHorrorPhoneComponent* PhoneComp = GetPhoneComponent();
	if (!FocusZoom || GetFuseMinigame() || (Interaction && Interaction->IsInspecting()) || (Journal && Journal->IsJournalOpen()) || (PhoneComp && PhoneComp->IsUIOpen()))
	{
		return;
	}

	FocusZoom->SetZooming(true);
}

void AHorrorPlayerPawn::DoZoomReleased()
{
	if (FocusZoom)
	{
		FocusZoom->SetZooming(false);
	}
}

void AHorrorPlayerPawn::DoCrouchPressed()
{
	if (GetFuseMinigame())
	{
		return;
	}

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bWantsCrouch = Movement && Movement->bWantsToCrouch;

	SetCrouching(bToggleCrouch ? !bWantsCrouch : true);
}

void AHorrorPlayerPawn::DoCrouchReleased()
{
	if (!bToggleCrouch)
	{
		SetCrouching(false);
	}
}

void AHorrorPlayerPawn::SetCrouching(bool bCrouch)
{
	if (bCrouch)
	{
		// not while inspecting or in a scripted scene that holds the player still
		if ((Interaction && Interaction->IsInspecting()) || IsMoveInputIgnored())
		{
			return;
		}

		Crouch();
	}
	else
	{
		// clears bWantsToCrouch; with no room above, the movement keeps trying until there is
		UnCrouch();
	}
}

void AHorrorPlayerPawn::DoDropPressed()
{
	if (GetFuseMinigame())
	{
		DropPressTime = -1.0;
		return;
	}

	DropPressTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;
}

void AHorrorPlayerPawn::DoDropReleased()
{
	if (DropPressTime < 0.0)
	{
		return;
	}

	const float Charge = GetThrowCharge();
	DropPressTime = -1.0;

	DropHeldItem(Charge);
}

float AHorrorPlayerPawn::GetThrowCharge() const
{
	const UWorld* World = GetWorld();
	if (DropPressTime < 0.0 || !World)
	{
		return -1.0f;
	}

	const float Held = static_cast<float>(World->GetTimeSeconds() - DropPressTime);
	if (Held < DropHoldThreshold)
	{
		return -1.0f;
	}

	return FMath::Clamp((Held - DropHoldThreshold) / FMath::Max(ThrowChargeTime, 0.05f), 0.0f, 1.0f);
}

bool AHorrorPlayerPawn::DropHeldItem(float Charge)
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	UInventoryComponent* PlayerInventory = PlayerController ? PlayerController->GetInventory() : nullptr;
	const UCameraComponent* Camera = GetFirstPersonCameraComponent();

	if (!PlayerInventory || !Camera)
	{
		return false;
	}

	// not while inspecting, in the journal or during a scripted scene
	const UJournalComponent* Journal = PlayerController->GetJournal();
	if ((Interaction && (Interaction->IsInspecting() || Interaction->IsInteractionBlocked())) || (Journal && Journal->IsJournalOpen()))
	{
		return false;
	}

	// the phone is in the hand (the hidden item stays put)
	const UHorrorPhoneComponent* PhoneComp = PlayerController->GetPhone();
	if (PhoneComp && PhoneComp->IsPhoneOut())
	{
		return false;
	}

	// right hand (or the two handed item), else the left
	AItemBase* Item = PlayerInventory->GetEquippedItem(EItemEquipHand::Right);
	if (!Item)
	{
		Item = PlayerInventory->GetEquippedItem(EItemEquipHand::Left);
	}
	if (!Item)
	{
		return false;
	}

	const FVector CameraLocation = Camera->GetComponentLocation();
	const FRotator CameraRotation = Camera->GetComponentRotation();
	const FVector Forward = CameraRotation.Vector();

	// release point in front of the camera, pulled back from a wall in the way
	FVector Location = CameraLocation + Forward * DropDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorDropItem), false, this);
	Params.AddIgnoredActor(Item);

	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, CameraLocation, Location, ECC_Visibility, Params))
	{
		Location = Hit.Location - Forward * 15.0f;
	}

	const bool bThrow = Charge >= 0.0f;
	const FVector ThrowDirection = (CameraRotation + FRotator(ThrowUpAngle, 0.0f, 0.0f)).Vector();
	const float ThrowSpeed = FMath::Lerp(MinThrowSpeed, MaxThrowSpeed, FMath::Clamp(Charge, 0.0f, 1.0f));

	const FVector Velocity = GetVelocity() + (bThrow ? ThrowDirection * ThrowSpeed : Forward * DropSpeed);

	if (!PlayerInventory->DropItemActor(Item, Location, FRotator(0.0f, CameraRotation.Yaw, 0.0f), Velocity, bThrow))
	{
		return false;
	}

	// heavy things don't fly: the mass is only known once the item simulates, so the throw speed is corrected now
	UStaticMeshComponent* ItemMesh = Item->GetMesh();
	if (bThrow && ItemMesh && ItemMesh->IsSimulatingPhysics())
	{
		const float Mass = FMath::Max(ItemMesh->GetMass(), 0.01f);
		const float MassScale = Mass <= ThrowFullSpeedMass ? 1.0f : FMath::Pow(ThrowFullSpeedMass / Mass, ThrowMassExponent);

		ItemMesh->SetPhysicsLinearVelocity(GetVelocity() + ThrowDirection * ThrowSpeed * MassScale);
		ItemMesh->SetPhysicsAngularVelocityInDegrees(ItemMesh->GetPhysicsAngularVelocityInDegrees() * MassScale);
	}

	return true;
}

UHorrorPhoneComponent* AHorrorPlayerPawn::GetPhoneComponent() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetController());
	return PlayerController ? PlayerController->GetPhone() : nullptr;
}

void AHorrorPlayerPawn::DoPhonePressed()
{
	// the phone stays away at a fuse box
	if (GetFuseMinigame())
	{
		return;
	}

	if (UHorrorPhoneComponent* PhoneComp = GetPhoneComponent())
	{
		PhoneComp->PhonePressed();
	}
}

void AHorrorPlayerPawn::DoPhoneReleased()
{
	if (UHorrorPhoneComponent* PhoneComp = GetPhoneComponent())
	{
		PhoneComp->PhoneReleased();
	}
}

void AHorrorPlayerPawn::DoPhoneNavigate(const FInputActionValue& Value)
{
	if (UHorrorPhoneComponent* PhoneComp = GetPhoneComponent())
	{
		PhoneComp->Navigate(Value.Get<FVector2D>());
	}
}

void AHorrorPlayerPawn::DoPhoneNavigateReleased()
{
	if (UHorrorPhoneComponent* PhoneComp = GetPhoneComponent())
	{
		PhoneComp->NavigateReleased();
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

// Copyright Epic Games, Inc. All Rights Reserved.

#include "FuseBox.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "FearComponent.h"
#include "HorrorGameplayTags.h"
#include "PowerSubsystem.h"
#include "QuestFunctionLibrary.h"

#define LOCTEXT_NAMESPACE "FuseBox"

AFuseBox::AFuseBox()
{
	FuseBoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FuseBoxMesh"));
	SetRootComponent(FuseBoxMesh);

	// a fuse is used up and needed again after every outage
	bConsumeRequiredItem = true;
	bStayUnlocked = false;

	RestoreText = LOCTEXT("RestorePower", "Restore power");
	LockedText = LOCTEXT("NeedsFuse", "Needs a fuse");
	UseItemText = LOCTEXT("InsertFuse", "Insert fuse");
}

void AFuseBox::BeginPlay()
{
	Super::BeginPlay();

	ApplyPowerState(true);
}

void AFuseBox::OnSaveDataLoaded_Implementation()
{
	// may come before or after BeginPlay; the lamps listen either way
	ApplyPowerState(true);

	Super::OnSaveDataLoaded_Implementation();
}

void AFuseBox::OnInteract_Implementation(APlayerController* InteractingController)
{
	// while powered there is nothing to fix: no fuse check, no fuse used up
	if (bPowered)
	{
		if (bPlayerCanCutPower)
		{
			TripPower();
			BP_OnInteracted(InteractingController);
			ReportQuestEvent(HorrorTags::Event_Interact_Used, InteractingController);
		}
		return;
	}

	// out: lock (fuse) check, then PerformInteract
	Super::OnInteract_Implementation(InteractingController);
}

void AFuseBox::PerformInteract(APlayerController* InteractingController)
{
	if (bRestoreOnInteract)
	{
		RestorePower();
	}
	else
	{
		BP_OnFuseBoxUsed(InteractingController);
	}

	Super::PerformInteract(InteractingController);
}

FText AFuseBox::GetInteractionText_Implementation() const
{
	if (bPowered)
	{
		return bPlayerCanCutPower ? PoweredText : FText::GetEmpty();
	}

	if (IsLocked())
	{
		return Super::GetInteractionText_Implementation();
	}

	return RestoreText.IsEmpty() ? InteractionText : RestoreText;
}

void AFuseBox::TripPower(bool bInstant)
{
	if (!bPowered)
	{
		return;
	}

	bPowered = false;
	ApplyPowerState(bInstant);

	if (!bInstant)
	{
		PlayPowerSound(PowerDownSound);

		if (FearOnPowerLoss > 0.0f)
		{
			if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
			{
				Fear->AddFear(FearOnPowerLoss);
			}
		}
	}

	BP_OnPowerLost(bInstant);
	ReportPowerEvent(HorrorTags::Event_Power_Lost, nullptr);
}

void AFuseBox::RestorePower(bool bInstant)
{
	if (bPowered)
	{
		return;
	}

	bPowered = true;
	ApplyPowerState(bInstant);

	if (!bInstant)
	{
		PlayPowerSound(PowerUpSound);
	}

	BP_OnPowerRestored(bInstant);
	ReportPowerEvent(HorrorTags::Event_Power_Restored, nullptr);
}

void AFuseBox::ApplyPowerState(bool bInstant)
{
	UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	if (!Power)
	{
		return;
	}

	for (const FGameplayTag& Circuit : Circuits)
	{
		Power->SetCircuitPowered(Circuit, bPowered, bInstant);
	}
}

void AFuseBox::PlayPowerSound(USoundBase* Sound) const
{
	if (!Sound)
	{
		return;
	}

	if (bPowerSoundsIn2D)
	{
		// not a UI sound: it should pause with the game
		UGameplayStatics::PlaySound2D(this, Sound, 1.0f, 1.0f, 0.0f, nullptr, this, /*bIsUISound*/ false);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

void AFuseBox::ReportPowerEvent(const FGameplayTag& EventTag, AActor* InstigatorActor) const
{
	FQuestEvent Event(EventTag);
	Event.ContextTags.AppendTags(Circuits);

	if (InteractableTag.IsValid())
	{
		Event.ContextTags.AddTag(InteractableTag);
	}

	Event.Instigator = InstigatorActor;
	UQuestFunctionLibrary::ReportEvent(this, Event);
}

#undef LOCTEXT_NAMESPACE

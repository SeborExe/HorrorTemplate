// MK Studios. 2026. All rights reserved.

#include "SaveKitIdComponent.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "SaveKitIdSubsystem.h"

USaveKitIdComponent::USaveKitIdComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FGuid USaveKitIdComponent::GetSaveId()
{
	EnsureId();
	UpdateRegistration();
	return SaveId;
}

void USaveKitIdComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureId();
	UpdateRegistration();
}

void USaveKitIdComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RegisteredId.IsValid())
	{
		if (USaveKitIdSubsystem* Registry = USaveKitIdSubsystem::Get(this))
		{
			Registry->Unregister(RegisteredId, GetOwner());
		}
		RegisteredId.Invalidate();
	}
	Super::EndPlay(EndPlayReason);
}

void USaveKitIdComponent::OnSaveDataLoaded_Implementation()
{
	UpdateRegistration();
}

void USaveKitIdComponent::EnsureId()
{
	if (SaveId.IsValid())
	{
		return;
	}

	const AActor* Owner = GetOwner();
	const bool bPlaced = Owner && (Owner->IsNetStartupActor() || Owner->HasAnyFlags(RF_WasLoaded));
	if (bPlaced && Owner->GetLevel())
	{
		// Postawiony w levelu: mapa (bez prefiksu PIE) + nazwa aktora - identyczne w każdej sesji, w PIE i w buildzie.
		const FString Key = UWorld::RemovePIEPrefix(Owner->GetLevel()->GetOutermost()->GetName()) + TEXT(".") + Owner->GetName();
		SaveId = FGuid::NewDeterministicGuid(Key);
	}
	else
	{
		SaveId = FGuid::NewGuid();
	}
}

void USaveKitIdComponent::UpdateRegistration()
{
	if (RegisteredId == SaveId || !GetWorld() || !HasBegunPlay())
	{
		return;
	}

	USaveKitIdSubsystem* Registry = USaveKitIdSubsystem::Get(this);
	if (!Registry)
	{
		return;
	}
	if (RegisteredId.IsValid())
	{
		Registry->Unregister(RegisteredId, GetOwner());
	}
	Registry->Register(SaveId, GetOwner());
	RegisteredId = SaveId;
}
// Copyright Epic Games, Inc. All Rights Reserved.


#include "ItemBase.h"
#include "Components/StaticMeshComponent.h"

AItemBase::AItemBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// items are event driven, no per-frame work
	PrimaryActorTick.bCanEverTick = false;

	// the mesh is the root of the item
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void AItemBase::BeginPlay()
{
	Super::BeginPlay();

	// set up the outline stencil once; the outline itself is toggled in Highlight/Unhighlight
	Mesh->SetCustomDepthStencilValue(HighlightStencilValue);
	Mesh->SetRenderCustomDepth(false);
}

void AItemBase::OnStashed()
{
	BP_OnStashed();
}

FSaveKitPolicy AItemBase::GetSavePolicy_Implementation() const
{
	FSaveKitPolicy Policy;

	// a held item is saved by its inventory, so it doesn't depend on the level it happens to be in
	Policy.bExcludeFromSave = bInInventory;

	// only affects runtime spawned items (e.g. ones the player put down); placed items always exist
	Policy.bRespawn = true;

	// items can be pushed around by physics
	Policy.bSaveTransform = true;

	return Policy;
}

void AItemBase::OnSaveDataLoaded_Implementation()
{
	OnItemStateRestored();
}

void AItemBase::OnItemStateRestored()
{
	BP_OnItemStateRestored();
}

void AItemBase::Highlight()
{
	if (bIsHighlighted)
	{
		return;
	}

	bIsHighlighted = true;

	Mesh->SetRenderCustomDepth(true);

	BP_OnHighlightChanged(true);
}

void AItemBase::Unhighlight()
{
	if (!bIsHighlighted)
	{
		return;
	}

	bIsHighlighted = false;

	Mesh->SetRenderCustomDepth(false);

	BP_OnHighlightChanged(false);
}

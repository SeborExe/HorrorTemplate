// Copyright Epic Games, Inc. All Rights Reserved.


#include "ItemBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HorrorNoise.h"
#include "HorrorSettings.h"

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

	// impact sounds; hit events only arrive while "Simulation Generates Hit Events" is on (set when dropped)
	Mesh->OnComponentHit.AddUniqueDynamic(this, &AItemBase::HandleMeshHit);
}

void AItemBase::OnDropped(bool bThrown)
{
	Mesh->SetNotifyRigidBodyCollision(true);
	LastImpactTime = -1.0;

	BP_OnDropped(bThrown);
}

void AItemBase::HandleMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bInInventory || !Mesh->IsSimulatingPhysics())
	{
		return;
	}

	// impulse / mass ~ the speed lost in the hit
	const float Speed = NormalImpulse.Size() / FMath::Max(Mesh->GetMass(), 0.1f);
	if (Speed < MinImpactSpeed)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastImpactTime >= 0.0 && Now - LastImpactTime < 0.12)
	{
		return;
	}
	LastImpactTime = Now;

	// 0.25 at the slowest heard hit .. 1 at FullImpactSpeed
	const float Strength = FMath::GetMappedRangeValueClamped(FVector2f(MinImpactSpeed, FMath::Max(FullImpactSpeed, MinImpactSpeed + 1.0f)), FVector2f(0.25f, 1.0f), Speed);

	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Hit.ImpactPoint, Strength);
	}

	// a thrown item is a distraction: AI hears where it lands
	UHorrorNoiseLibrary::ReportNoise(this, Hit.ImpactPoint, ImpactNoiseLoudness * Strength, this, TEXT("Impact"));

	BP_OnImpact(Speed, Hit.ImpactPoint);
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

void AItemBase::PlayPickupSound()
{
	HorrorDefaultSounds::Fill(PickupSound, &UHorrorProjectSettings::ItemPickupSound);
	if (PickupSound)
	{
		UGameplayStatics::PlaySound2D(this, PickupSound, 1.0f, 1.0f, 0.0f, nullptr, nullptr, /*bIsUISound*/ false);
	}
}

// Quest System plugin

#include "QuestTriggerVolume.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "QuestFunctionLibrary.h"
#include "QuestSystemTypes.h"

AQuestTriggerVolume::AQuestTriggerVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(200.f, 200.f, 100.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->SetGenerateOverlapEvents(true);
	Box->ShapeColor = FColor(255, 200, 0);
	SetRootComponent(Box);

	SetHidden(true);
}

void AQuestTriggerVolume::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		Box->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::HandleBeginOverlap);
	}
}

void AQuestTriggerVolume::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bConsumed || !OtherActor || !EventTag.IsValid())
	{
		return;
	}

	if (bOnlyPlayerPawns)
	{
		const APawn* Pawn = Cast<APawn>(OtherActor);
		if (!Pawn || !Pawn->IsPlayerControlled())
		{
			return;
		}
	}

	FQuestEvent Event(EventTag, Amount, ContextTags);
	Event.Instigator = OtherActor;

	if (UQuestFunctionLibrary::ReportEvent(this, Event))
	{
		bConsumed = bTriggerOnce;
		OnQuestTriggered(OtherActor);
	}
}

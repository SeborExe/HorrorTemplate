// Quest System plugin

#include "QuestFunctionLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "QuestManagerComponent.h"
#include "QuestSettings.h"

#define LOCTEXT_NAMESPACE "QuestFunctionLibrary"

namespace QuestLibraryPrivate
{
	static AController* ResolveController(AActor* ForActor)
	{
		if (AController* Controller = Cast<AController>(ForActor))
		{
			return Controller;
		}
		if (const APawn* Pawn = Cast<APawn>(ForActor))
		{
			return Pawn->GetController();
		}
		if (const APlayerState* PlayerState = Cast<APlayerState>(ForActor))
		{
			return PlayerState->GetOwningController();
		}
		return nullptr;
	}

	static APlayerState* ResolvePlayerState(AActor* ForActor)
	{
		if (APlayerState* PlayerState = Cast<APlayerState>(ForActor))
		{
			return PlayerState;
		}
		if (const APawn* Pawn = Cast<APawn>(ForActor))
		{
			return Pawn->GetPlayerState();
		}
		if (const AController* Controller = Cast<AController>(ForActor))
		{
			return Controller->PlayerState;
		}
		return nullptr;
	}

	static UQuestManagerComponent* FindOn(const AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UQuestManagerComponent>() : nullptr;
	}

	static UQuestManagerComponent* FindAt(UWorld* World, EQuestManagerLocation Location, AActor* ForActor)
	{
		switch (Location)
		{
		case EQuestManagerLocation::GameState:
			return FindOn(World->GetGameState());

		case EQuestManagerLocation::PlayerState:
		{
			APlayerState* PlayerState = ResolvePlayerState(ForActor);
			if (!PlayerState)
			{
				if (const APlayerController* LocalPC = World->GetFirstPlayerController())
				{
					PlayerState = LocalPC->PlayerState;
				}
			}
			return FindOn(PlayerState);
		}

		case EQuestManagerLocation::PlayerController:
		{
			AController* Controller = ResolveController(ForActor);
			if (!Controller)
			{
				Controller = World->GetFirstPlayerController();
			}
			return FindOn(Controller);
		}
		}
		return nullptr;
	}
}

UQuestManagerComponent* UQuestFunctionLibrary::GetQuestManager(const UObject* WorldContextObject, AActor* ForActor)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return nullptr;
	}

	const EQuestManagerLocation Preferred = GetDefault<UQuestSettings>()->ManagerLocation;
	if (UQuestManagerComponent* Manager = QuestLibraryPrivate::FindAt(World, Preferred, ForActor))
	{
		return Manager;
	}

	for (const EQuestManagerLocation Location : { EQuestManagerLocation::GameState, EQuestManagerLocation::PlayerState, EQuestManagerLocation::PlayerController })
	{
		if (Location != Preferred)
		{
			if (UQuestManagerComponent* Manager = QuestLibraryPrivate::FindAt(World, Location, ForActor))
			{
				return Manager;
			}
		}
	}

	return nullptr;
}

bool UQuestFunctionLibrary::ReportQuestEvent(const UObject* WorldContextObject, FGameplayTag EventTag, const FGameplayTagContainer& ContextTags, int32 Amount, AActor* Instigator)
{
	FQuestEvent Event(EventTag, Amount, ContextTags);
	Event.Instigator = Instigator;
	return ReportEvent(WorldContextObject, Event);
}

bool UQuestFunctionLibrary::ReportEvent(const UObject* WorldContextObject, const FQuestEvent& Event)
{
	UQuestManagerComponent* Manager = GetQuestManager(WorldContextObject, Cast<AActor>(Event.Instigator.Get()));
	if (!Manager)
	{
		UE_LOG(LogQuestSystem, Warning, TEXT("ReportQuestEvent %s: no quest manager found."), *Event.EventTag.ToString());
		return false;
	}
	return Manager->ReportEventStruct(Event);
}

bool UQuestFunctionLibrary::HasGrantedQuestTag(const UObject* WorldContextObject, FGameplayTag Tag, AActor* ForActor)
{
	const UQuestManagerComponent* Manager = GetQuestManager(WorldContextObject, ForActor);
	return Manager && Manager->HasGrantedTag(Tag);
}

FText UQuestFunctionLibrary::GetObjectiveProgressText(const FQuestObjectiveView& Objective)
{
	if (Objective.TargetCount <= 1)
	{
		return FText::GetEmpty();
	}
	return FText::Format(LOCTEXT("Progress", "{0} / {1}"), FText::AsNumber(Objective.CurrentCount), FText::AsNumber(Objective.TargetCount));
}

#undef LOCTEXT_NAMESPACE

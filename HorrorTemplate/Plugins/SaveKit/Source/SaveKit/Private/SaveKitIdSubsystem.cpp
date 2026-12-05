// MK Studios. 2026. All rights reserved.

#include "SaveKitIdSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "SaveKitIdComponent.h"
#include "SaveKitTypes.h"

// ============================================================================ FSaveKitActorRef

void FSaveKitActorRef::Set(AActor* Actor)
{
	if (!Actor)
	{
		Reset();
		return;
	}

	Id = USaveKitRefLibrary::GetActorSaveId(Actor);
	Cached = Actor;
	if (!Id.IsValid())
	{
		UE_LOG(LogSaveKit, Error, TEXT("SaveKit Actor Ref: %s nie ma komponentu SaveKit Id - referencja nie przetrwa zapisu."), *Actor->GetName());
	}
}

void FSaveKitActorRef::Reset()
{
	Id.Invalidate();
	Cached.Reset();
}

AActor* FSaveKitActorRef::Get(const UObject* WorldContext) const
{
	if (!Id.IsValid())
	{
		return Cached.Get();
	}
	if (AActor* Actor = Cached.Get())
	{
		return Actor;
	}

	const USaveKitIdSubsystem* Registry = USaveKitIdSubsystem::Get(WorldContext);
	AActor* Found = Registry ? Registry->FindActorById(Id) : nullptr;
	Cached = Found;
	return Found;
}

// ============================================================================ USaveKitIdSubsystem

USaveKitIdSubsystem* USaveKitIdSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<USaveKitIdSubsystem>() : nullptr;
}

bool USaveKitIdSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USaveKitIdSubsystem::Register(const FGuid& Id, AActor* Actor)
{
	if (!Id.IsValid() || !Actor)
	{
		return;
	}

	TWeakObjectPtr<AActor>& Slot = Actors.FindOrAdd(Id);
	if (Slot.IsValid() && Slot.Get() != Actor)
	{
		UE_LOG(LogSaveKit, Warning, TEXT("SaveKit Id %s: %s zastępuje %s (zduplikowane ID)."),
			*Id.ToString(), *Actor->GetName(), *Slot->GetName());
	}
	Slot = Actor;
}

void USaveKitIdSubsystem::Unregister(const FGuid& Id, const AActor* Actor)
{
	if (const TWeakObjectPtr<AActor>* Slot = Actors.Find(Id))
	{
		if (!Slot->IsValid() || Slot->Get() == Actor)
		{
			Actors.Remove(Id);
		}
	}
}

AActor* USaveKitIdSubsystem::FindActorById(FGuid Id) const
{
	const TWeakObjectPtr<AActor>* Slot = Actors.Find(Id);
	return Slot ? Slot->Get() : nullptr;
}

// ============================================================================ USaveKitRefLibrary

FSaveKitActorRef USaveKitRefLibrary::MakeActorRef(AActor* Actor)
{
	FSaveKitActorRef Ref;
	Ref.Set(Actor);
	return Ref;
}

AActor* USaveKitRefLibrary::ResolveActorRef(const UObject* WorldContextObject, const FSaveKitActorRef& Ref)
{
	return Ref.Get(WorldContextObject);
}

FGuid USaveKitRefLibrary::GetActorSaveId(AActor* Actor)
{
	USaveKitIdComponent* IdComponent = Actor ? Actor->FindComponentByClass<USaveKitIdComponent>() : nullptr;
	return IdComponent ? IdComponent->GetSaveId() : FGuid();
}
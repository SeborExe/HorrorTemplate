// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhotoTargetComponent.h"
#include "HorrorPhoneCameraComponent.h"
#include "HorrorGameplayTags.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "GameFramework/Actor.h"
#include "Components/PrimitiveComponent.h"

UHorrorPhotoTargetComponent::UHorrorPhotoTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHorrorPhotoTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	UpdateOwnerLighting();

	// hide the owner from the player's view right away (ThroughCamera / OnlyOnPhoto)
	if (UHorrorPhoneCameraComponent* PhoneCamera = UHorrorPhoneCameraComponent::Get(this))
	{
		PhoneCamera->RefreshTargetVisibility();
	}
}

void UHorrorPhotoTargetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		if (UHorrorPhoneCameraComponent* PhoneCamera = UHorrorPhoneCameraComponent::Get(this))
		{
			PhoneCamera->RefreshTargetVisibility();
		}
	}
}

void UHorrorPhotoTargetComponent::SetPhotoVisibility(EHorrorPhotoVisibility NewVisibility)
{
	if (Visibility == NewVisibility)
	{
		return;
	}

	Visibility = NewVisibility;
	UpdateOwnerLighting();

	if (UHorrorPhoneCameraComponent* PhoneCamera = UHorrorPhoneCameraComponent::Get(this))
	{
		PhoneCamera->RefreshTargetVisibility();
	}
}

void UHorrorPhotoTargetComponent::UpdateOwnerLighting()
{
	const bool bStrip = bStripHiddenLighting && Visibility != EHorrorPhotoVisibility::Always;

	if (bStrip && SavedLighting.IsEmpty())
	{
		// an emissive "only through the camera" sign would otherwise tint the room through Lumen for everyone
		TArray<UPrimitiveComponent*> Prims;
		if (AActor* TargetOwner = GetOwner())
		{
			TargetOwner->GetComponents<UPrimitiveComponent>(Prims);
		}

		for (UPrimitiveComponent* Prim : Prims)
		{
			FHorrorSavedPrimitiveLighting& Entry = SavedLighting.AddDefaulted_GetRef();
			Entry.Primitive = Prim;
			Entry.bAffectIndirect = Prim->bAffectDynamicIndirectLighting;
			Entry.bCastShadow = Prim->CastShadow;

			Prim->SetAffectDynamicIndirectLighting(false);
			Prim->SetCastShadow(false);
		}
	}
	else if (!bStrip && !SavedLighting.IsEmpty())
	{
		for (const FHorrorSavedPrimitiveLighting& Entry : SavedLighting)
		{
			if (UPrimitiveComponent* Prim = Entry.Primitive.Get())
			{
				Prim->SetAffectDynamicIndirectLighting(Entry.bAffectIndirect);
				Prim->SetCastShadow(Entry.bCastShadow);
			}
		}
		SavedLighting.Reset();
	}
}

void UHorrorPhotoTargetComponent::NotifyPhotographed()
{
	if (!StoryTagsToGrant.IsEmpty())
	{
		if (UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this))
		{
			QuestLog->GrantTags(StoryTagsToGrant);
		}
	}

	FGameplayTagContainer ContextTags;
	if (PhotoTag.IsValid())
	{
		ContextTags.AddTag(PhotoTag);
	}
	UQuestFunctionLibrary::ReportQuestEvent(this, HorrorTags::Event_Phone_PhotoTaken, ContextTags, 1, GetOwner());

	OnPhotographed.Broadcast();
}

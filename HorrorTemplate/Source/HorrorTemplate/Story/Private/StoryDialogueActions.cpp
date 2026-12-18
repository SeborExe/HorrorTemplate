// Copyright Epic Games, Inc. All Rights Reserved.

#include "StoryDialogueActions.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraShakeBase.h"
#include "HorrorCameraLibrary.h"
#include "MonologueComponent.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "HorrorMessagesComponent.h"
#include "HorrorPhoneCallComponent.h"
#include "HorrorPhoneComponent.h"
#include "Dialogue/DialogueAsset.h"
#include "HorrorTemplate.h"

#define LOCTEXT_NAMESPACE "StoryDialogueActions"

namespace StoryDialogueActionsPrivate
{
	/** The quest log of the player in the conversation (or the first local player's) */
	static UQuestManagerComponent* FindQuestManager(const UObject* WorldContext, APlayerController* PlayerController)
	{
		UQuestManagerComponent* Manager = UQuestFunctionLibrary::GetQuestManager(WorldContext, PlayerController);

		if (!Manager)
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': no quest manager found."), *GetNameSafe(WorldContext));
		}

		return Manager;
	}
}

// ---------------------------------------------------------------- Grant Story Tags

void UDialogueAction_GrantStoryTags::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	if (UQuestManagerComponent* Manager = StoryDialogueActionsPrivate::FindQuestManager(this, PlayerController))
	{
		Manager->RemoveTags(TagsToRemove);
		Manager->GrantTags(TagsToGrant);
	}
}

FText UDialogueAction_GrantStoryTags::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("GrantDesc", "Grant {0} / remove {1}"),
		FText::FromString(TagsToGrant.ToStringSimple()),
		FText::FromString(TagsToRemove.ToStringSimple()));
}

// ---------------------------------------------------------------- Report Quest Event

void UDialogueAction_ReportQuestEvent::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	if (!EventTag.IsValid())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': EventTag is empty."), *GetNameSafe(this));
		return;
	}

	UQuestFunctionLibrary::ReportQuestEvent(this, EventTag, ContextTags, Amount, PlayerController);
}

FText UDialogueAction_ReportQuestEvent::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("ReportDesc", "Quest event {0}"), FText::FromString(EventTag.ToString()));
}

// ---------------------------------------------------------------- Start Quest

void UDialogueAction_StartQuest::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UQuestManagerComponent* Manager = StoryDialogueActionsPrivate::FindQuestManager(this, PlayerController);

	if (Manager && !Manager->StartQuestByTag(QuestTag, bIgnoreRequirements))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': quest %s did not start (unknown, already running or requirements not met)."),
			*GetNameSafe(this), *QuestTag.ToString());
	}
}

FText UDialogueAction_StartQuest::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("StartDesc", "Start quest {0}"), FText::FromString(QuestTag.ToString()));
}

// ---------------------------------------------------------------- Play Monologue

void UDialogueAction_PlayMonologue::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UHorrorMonologueLibrary::PlayComment(PlayerController ? static_cast<const UObject*>(PlayerController) : this, Monologue, Mode);
}

FText UDialogueAction_PlayMonologue::GetDescription_Implementation() const
{
	if (Monologue.Monologue)
	{
		return FText::Format(LOCTEXT("MonologueDesc", "Monologue {0}"), FText::FromString(GetNameSafe(Monologue.Monologue)));
	}

	return FText::Format(LOCTEXT("MonologueLineDesc", "Say \"{0}\""), Monologue.Line.Text);
}

// ---------------------------------------------------------------- Play Camera Shake

void UDialogueAction_PlayCameraShake::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	// single player: the shake goes to player 0; the controller (or this action) only supplies the world
	UHorrorCameraLibrary::PlayCameraShake(PlayerController ? static_cast<const UObject*>(PlayerController) : this, Shake, Scale);
}

FText UDialogueAction_PlayCameraShake::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("ShakeDesc", "Camera shake {0}"), FText::FromString(GetNameSafe(*Shake)));
}

// ---------------------------------------------------------------- Start Phone Conversation

void UDialogueAction_StartPhoneConversation::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UHorrorMessagesComponent* Messages = PlayerController ? PlayerController->FindComponentByClass<UHorrorMessagesComponent>() : nullptr;
	if (!Messages)
	{
		Messages = UHorrorMessagesComponent::Get(this);
	}

	if (!Messages || !Messages->StartPhoneConversation(Contact, Conversation, bReplaceRunning))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': phone conversation %s with %s did not start."),
			*GetNameSafe(this), *GetNameSafe(Conversation), *GetNameSafe(Contact));
	}
}

FText UDialogueAction_StartPhoneConversation::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("PhoneDesc", "Phone: {0} writes {1}"),
		FText::FromString(GetNameSafe(Contact)), FText::FromString(GetNameSafe(Conversation)));
}

// ---------------------------------------------------------------- Start Phone Call

void UDialogueAction_StartPhoneCall::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UHorrorPhoneCallComponent* Calls = PlayerController ? PlayerController->FindComponentByClass<UHorrorPhoneCallComponent>() : nullptr;
	if (!Calls)
	{
		Calls = UHorrorPhoneCallComponent::Get(this);
	}

	// it rings during the talk and can be answered once the talk is over; from inside a call it is refused (one call at a time)
	if (!Calls || !Calls->StartPhoneCall(Contact, Conversation, RingTime, bCanDecline))
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': phone call %s from %s did not start."),
			*GetNameSafe(this), *GetNameSafe(Conversation), *GetNameSafe(Contact));
	}
}

FText UDialogueAction_StartPhoneCall::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("CallDesc", "Phone: {0} calls ({1})"),
		FText::FromString(GetNameSafe(Contact)), FText::FromString(GetNameSafe(Conversation)));
}

// ---------------------------------------------------------------- Set Phone Time

void UDialogueAction_SetPhoneTime::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UHorrorPhoneComponent* PhoneComponent = PlayerController ? PlayerController->FindComponentByClass<UHorrorPhoneComponent>() : nullptr;
	if (!PhoneComponent)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Dialogue action '%s': no phone component on the player controller."), *GetNameSafe(this));
		return;
	}

	if (bAdvance)
	{
		PhoneComponent->AdvancePhoneTime(AdvanceMinutes);
	}
	else
	{
		PhoneComponent->SetPhoneTime(Hour, Minute);
	}
}

FText UDialogueAction_SetPhoneTime::GetDescription_Implementation() const
{
	if (bAdvance)
	{
		return FText::Format(LOCTEXT("AdvanceTimeDesc", "Phone clock +{0} min"), FText::AsNumber(AdvanceMinutes));
	}

	return FText::FromString(FString::Printf(TEXT("Phone clock %02d:%02d"), Hour, Minute));
}

#undef LOCTEXT_NAMESPACE

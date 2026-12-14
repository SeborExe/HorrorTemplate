// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 *  Native gameplay tags the game code reports to the Quest System.
 *  Defined in C++, so they exist without any entry in Config/DefaultGameplayTags.ini
 *  and show up in every tag picker (quest objectives, dialogue conditions, ...).
 *
 *  Event tags match hierarchically in quest objectives: an objective listening to
 *  Event.Interact progresses on Event.Interact.Used, .Unlocked and .Denied alike.
 */
namespace HorrorTags
{
	/** An item was picked up into the inventory. Context: the item's ItemTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Item_PickedUp);

	/** An AInteractiveObject was used (lock check passed). Context: its InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Used);

	/** An AInteractiveObject's lock was opened for good. Context: its InteractableTag and RequiredItemTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Unlocked);

	/** The player tried a locked AInteractiveObject without the required item. Context: its InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact_Denied);

	/** An AJumpscareActor fired. Context: its ScareTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Scare_Triggered);

	/** A UWatchableComponent came into the player's view. Context: its WatchTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Watch_Seen);

	/** The player looked at a UWatchableComponent (for its LookTimeThreshold, if set). Context: its WatchTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Watch_LookedAt);

	/** An AHorrorEventTrigger fired. Context: its TriggerTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Trigger_Fired);

	/** An ADoorActor started opening. Context: its InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Door_Opened);

	/** An ADoorActor shut completely. Context: its InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Door_Closed);

	/** An AFuseBox lost power. Context: its Circuits and InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Power_Lost);

	/** An AFuseBox got power back. Context: its Circuits and InteractableTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Power_Restored);

	/** An ANoteItem was read for the first time. Context: its NoteTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Note_Read);

	/** A conversation with an AHorrorNPC ended. Context: its NPCTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_NPC_Talked);

	/** A phone message came from a contact (UHorrorMessagesComponent). Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_MessageReceived);

	/** A phone conversation reached its end. Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_ConversationFinished);

	/** A phone photo captured a UHorrorPhotoTargetComponent. Context: its PhotoTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_PhotoTaken);

	/** An incoming phone call was answered (UHorrorPhoneCallComponent). Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_CallAnswered);

	/** An incoming phone call rang out unanswered. Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_CallMissed);

	/** The player declined an incoming phone call. Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_CallDeclined);

	/** An answered phone call ended (its dialogue ended). Context: the contact's ContactTag */
	HORRORTEMPLATE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Phone_CallFinished);
}

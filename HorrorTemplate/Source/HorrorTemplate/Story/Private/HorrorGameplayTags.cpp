// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorGameplayTags.h"

namespace HorrorTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Item_PickedUp, "Event.Item.PickedUp", "An item was picked up. Context: the item's ItemTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Interact_Used, "Event.Interact.Used", "An interactive object was used. Context: its InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Interact_Unlocked, "Event.Interact.Unlocked", "A lock was opened for good. Context: InteractableTag + RequiredItemTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Interact_Denied, "Event.Interact.Denied", "A locked object was tried without its item. Context: its InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Scare_Triggered, "Event.Scare.Triggered", "A jumpscare fired. Context: its ScareTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Watch_Seen, "Event.Watch.Seen", "A watchable object came into the player's view. Context: its WatchTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Watch_LookedAt, "Event.Watch.LookedAt", "The player looked at a watchable object (for its look time, if set). Context: its WatchTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Trigger_Fired, "Event.Trigger.Fired", "An event trigger fired. Context: its TriggerTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Door_Opened, "Event.Door.Opened", "A door started opening. Context: its InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Door_Closed, "Event.Door.Closed", "A door shut completely. Context: its InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Power_Lost, "Event.Power.Lost", "A fuse box lost power. Context: its Circuits + InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Power_Restored, "Event.Power.Restored", "A fuse box got power back. Context: its Circuits + InteractableTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Note_Read, "Event.Note.Read", "A note was read for the first time. Context: its NoteTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_NPC_Talked, "Event.NPC.Talked", "A conversation with an NPC ended. Context: its NPCTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_MessageReceived, "Event.Phone.MessageReceived", "A phone message came from a contact. Context: its ContactTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_ConversationFinished, "Event.Phone.ConversationFinished", "A phone conversation reached its end. Context: the contact's ContactTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_PhotoTaken, "Event.Phone.PhotoTaken", "A phone photo captured a photo target. Context: its PhotoTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_CallAnswered, "Event.Phone.CallAnswered", "An incoming phone call was answered. Context: the contact's ContactTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_CallMissed, "Event.Phone.CallMissed", "An incoming phone call rang out unanswered. Context: the contact's ContactTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_CallDeclined, "Event.Phone.CallDeclined", "The player declined an incoming phone call. Context: the contact's ContactTag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Phone_CallFinished, "Event.Phone.CallFinished", "An answered phone call ended. Context: the contact's ContactTag");
}

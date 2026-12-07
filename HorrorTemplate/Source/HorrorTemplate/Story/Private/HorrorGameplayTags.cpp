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
}

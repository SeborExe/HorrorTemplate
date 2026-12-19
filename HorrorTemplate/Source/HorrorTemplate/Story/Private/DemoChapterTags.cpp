// Copyright Epic Games, Inc. All Rights Reserved.

#include "NativeGameplayTags.h"

/**
 *  Gameplay tags of the demo chapter (Lvl_Demo_House, Docs/DemoChapter_Design.md), defined natively so the chapter needs
 *  no Config/DefaultGameplayTags.ini entries. They show up in every tag picker of the editor. Nothing in C++ uses them.
 */
namespace DemoChapterTags
{
	// quest + steps
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Quest_Demo_HouseSitting, "Quest.Demo.HouseSitting");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_GetInside, "Step.Demo.GetInside");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_LockUp, "Step.Demo.LockUp");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Neighbour, "Step.Demo.Neighbour");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Photo, "Step.Demo.Photo");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Bed, "Step.Demo.Bed");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Call, "Step.Demo.Call");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Power, "Step.Demo.Power");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Keys, "Step.Demo.Keys");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Step_Demo_Escape, "Step.Demo.Escape");

	// objectives
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_FindKey, "Objective.Demo.FindKey");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_UnlockFront, "Objective.Demo.UnlockFront");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_BoltBackDoor, "Objective.Demo.BoltBackDoor");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_PorchLight, "Objective.Demo.PorchLight");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_ReplyCarol, "Objective.Demo.ReplyCarol");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_TalkHale, "Objective.Demo.TalkHale");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_TakePhoto, "Objective.Demo.TakePhoto");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_Sleep, "Objective.Demo.Sleep");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_AnswerCall, "Objective.Demo.AnswerCall");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_FixPower, "Objective.Demo.FixPower");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_CarKeys, "Objective.Demo.CarKeys");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Objective_Demo_ReachCar, "Objective.Demo.ReachCar");

	// story flags (granted by steps, triggers, dialogue options; event triggers wait for them)
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_Inside, "Fact.Demo.Inside");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_LockedUp, "Fact.Demo.LockedUp");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_MetHale, "Fact.Demo.MetHale");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_PhotoTaken, "Fact.Demo.PhotoTaken");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_WatcherTreeline, "Fact.Demo.WatcherTreeline");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_Slept, "Fact.Demo.Slept");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_PowerOut, "Fact.Demo.PowerOut");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_WatcherGarden, "Fact.Demo.WatcherGarden");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_PowerBack, "Fact.Demo.PowerBack");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_HuntStarted, "Fact.Demo.HuntStarted");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_HasCarKeys, "Fact.Demo.HasCarKeys");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Fact_Demo_Escaped, "Fact.Demo.Escaped");

	// event trigger context tags
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Trigger_Demo_Start, "Trigger.Demo.Start");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Trigger_Demo_BackInside, "Trigger.Demo.BackInside");

	// interactables, items, photos, people, power
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_FrontDoor, "Object.Demo.FrontDoor");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_BackDoor, "Object.Demo.BackDoor");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_BackDoorBolt, "Object.Demo.BackDoorBolt");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_PorchSwitch, "Object.Demo.PorchSwitch");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_Bed, "Object.Demo.Bed");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_FuseBox, "Object.Demo.FuseBox");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Object_Demo_Car, "Object.Demo.Car");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Item_Key_Demo_House, "Item.Key.Demo.House");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Item_Key_Demo_Car, "Item.Key.Demo.Car");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Photo_Demo_Backyard, "Photo.Demo.Backyard");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Contact_Demo_Carol, "Contact.Demo.Carol");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Contact_Demo_Unknown, "Contact.Demo.Unknown");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(NPC_Demo_Hale, "NPC.Demo.Hale");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Power_Demo_House, "Power.Demo.House");
}

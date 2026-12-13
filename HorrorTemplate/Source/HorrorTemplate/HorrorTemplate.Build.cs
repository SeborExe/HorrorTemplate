// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class HorrorTemplate : ModuleRules
{
	public HorrorTemplate(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"GameplayTags",
			"UMG",
			"Slate",
			// FReply (menu widgets handle Escape in NativeOnKeyDown)
			"SlateCore",
			// UHorrorProjectSettings (Project Settings -> Game -> Horror Template), used in a public header
			"DeveloperSettings",
			// own project plugins (HorrorTemplate/Plugins)
			"QuestSystem",
			"DialogueSystem",
			"SaveKit"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			// engine plugin (enabled by default): Perlin noise / wave camera shake patterns
			"EngineCameras",
			// physical surface types for footsteps (EPhysicalSurface)
			"PhysicsCore",
			// NavMesh queries for the stalker (random search points)
			"NavigationSystem",
			// UHorrorDialogueWidget derives from the DialogueSystem's CommonUI widget
			"CommonUI"
		});

		PublicIncludePaths.AddRange(new string[] {
			"HorrorTemplate",
			"HorrorTemplate/AI/Public",
			"HorrorTemplate/Camera/Public",
			"HorrorTemplate/Events/Public",
			"HorrorTemplate/Interaction/Public",
			"HorrorTemplate/Items/Public",
			"HorrorTemplate/Phone/Public",
			"HorrorTemplate/Player/Public",
			"HorrorTemplate/Power/Public",
			"HorrorTemplate/Story/Public",
			"HorrorTemplate/UI/Public",
			"HorrorTemplate/Variant_Horror",
			"HorrorTemplate/Variant_Horror/UI",
			"HorrorTemplate/Variant_Shooter",
			"HorrorTemplate/Variant_Shooter/AI",
			"HorrorTemplate/Variant_Shooter/UI",
			"HorrorTemplate/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

// MK Studios. 2026. All rights reserved.

using UnrealBuildTool;

public class SaveKit : ModuleRules
{
	public SaveKit(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings" // USaveKitSettings : UDeveloperSettings
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ImageWrapper",     // miniatury JPEG
			"ApplicationCore"   // IPlatformInputDeviceMapper (uzytkownik platformy na konsolach)
		});
	}
}

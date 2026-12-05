// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ZombieEscape : ModuleRules
{
	public ZombieEscape(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Code lives in feature folders (Core, Player, Weapons...). Includes are written relative to the module root.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "NavigationSystem", "AIModule", "GameplayTasks", "Niagara", "EnhancedInput", "UMG", "Slate", "SlateCore" });
	}
}

// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class projgaia : ModuleRules
{
	public projgaia(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Permet les includes du type "World/GaiaWorldGenerator.h" depuis n'importe quel dossier du module.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"ProceduralMeshComponent", // terrain et vegetation generes a la volee
			"AIModule", "GameplayTasks" // controleurs IA des creatures
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ImageWrapper" }); // export PNG des cartes
	}
}

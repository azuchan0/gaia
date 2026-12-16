using UnrealBuildTool;

public class projgaia : ModuleRules
{
	public projgaia(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"ProceduralMeshComponent",
			"AIModule", "GameplayTasks"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ImageWrapper" });
	}
}

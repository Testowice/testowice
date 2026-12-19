using UnrealBuildTool;

public class WorldGame : ModuleRules
{
	public WorldGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "AudioExtensions", "RenderCore", "RHI", "ProceduralMeshComponent" });
	}
}

using UnrealBuildTool;

public class AshenDungeon : ModuleRules
{
	public AshenDungeon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Slate", "SlateCore", "AssetRegistry", "AIModule", "Json", "ProceduralMeshComponent", "NavigationSystem", "Niagara" });
		// Its towns, movements and patterns are read from files of its own, which have to go along with a finished game.
		RuntimeDependencies.Add("$(PluginDir)/Resources/...", StagedFileType.NonUFS);
	}
}

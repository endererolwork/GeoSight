// Copyright (c) 2026 Ender Erol. MIT License.

using UnrealBuildTool;

public class GeoSight : ModuleRules
{
	public GeoSight(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"CesiumRuntime",
			"GeoSightCore",
			"ProceduralMeshComponent"
		});

		// Play-mode what-if panel (Slate, no UMG/Blueprint) and its key bindings.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"Slate",
			"SlateCore"
		});
	}
}

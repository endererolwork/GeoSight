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
	}
}

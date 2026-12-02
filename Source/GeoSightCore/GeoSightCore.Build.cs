// Copyright (c) 2026 Ender Erol. MIT License.

using UnrealBuildTool;

/// <summary>
/// Engine-independent algorithms (no UObjects, no world). Depends on Core only,
/// so everything here can be unit-tested without loading a level or Cesium.
/// </summary>
public class GeoSightCore : ModuleRules
{
	public GeoSightCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core"
		});
	}
}

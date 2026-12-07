// Copyright (c) 2026 Ender Erol. MIT License.

using UnrealBuildTool;

/// <summary>
/// Automation specs for GeoSightCore. Editor-only module: tests run from the
/// Session Frontend or the command line, never in a shipped game.
/// </summary>
public class GeoSightTests : ModuleRules
{
	public GeoSightTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"GeoSightCore",
			"Json"
		});
	}
}

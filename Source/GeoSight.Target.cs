// Copyright (c) 2026 Ender Erol. MIT License.

using UnrealBuildTool;

public class GeoSightTarget : TargetRules
{
	public GeoSightTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GeoSight");
	}
}

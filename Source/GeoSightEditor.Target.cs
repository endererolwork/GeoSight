// Copyright (c) 2026 Ender Erol. MIT License.

using UnrealBuildTool;

public class GeoSightEditorTarget : TargetRules
{
	public GeoSightEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GeoSight");
	}
}

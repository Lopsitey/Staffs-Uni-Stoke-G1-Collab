using UnrealBuildTool;
using System.Collections.Generic;

public class StepsToTheStarsTarget : TargetRules
{
	public StepsToTheStarsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;

		ExtraModuleNames.AddRange(new string[] { "G1Collab" });
	}
}

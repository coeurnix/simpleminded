// Copyright (c) 2026 Coeurnix. MIT License.

using UnrealBuildTool;

public class Simpleminded : ModuleRules
{
	public Simpleminded(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"UMG", "Slate", "SlateCore", "AIModule", "NavigationSystem",
			"WebBrowser", "ImageCore", "Json", "JsonUtilities", "AudioCapture", "AudioCaptureCore",
			"AudioMixer", "AnimGraphRuntime", "TryllClient", "RenderCore", "RHI"
		});
	}
}

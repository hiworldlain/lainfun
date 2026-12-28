using UnrealBuildTool;

public class LainFunSimCore : ModuleRules
{
    public LainFunSimCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bUseUnity = false;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core"
        });

        PublicDefinitions.Add("LAINFUN_WITH_UNREAL=1");
    }
}

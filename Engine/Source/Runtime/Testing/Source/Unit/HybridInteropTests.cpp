#include "PreRequisites.h"
#include "Plugin/PluginManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TScriptAsset.hpp"
#include "TScriptHeaderGen.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(HybridInterop, TScriptHeaderGen_HashIdsAndIndexHeader)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_HybridInterop";
    const TEString genDir = tempDir / "Generated";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(genDir);

    const TEString srcV1 = "class HeroScript\n"
                           "    T_REGISTER_PROPERTY(float, Speed, 10.0)\n"
                           "    on_ready() {}\n";

    TScriptProgram progV1;
    TE_CHECK(TScriptParser::ValidateSource(srcV1, nullptr, &progV1));

    const TEString headerPath = genDir / "HeroScript.generated.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(progV1, headerPath));
    TE_CHECK(TEFileSystem::Exists(headerPath));

    TEString contentV1 = TEFileSystem::ReadAllText(headerPath);
    TE_CHECK(contentV1.Contains("class HeroScriptView"));
    TE_CHECK(contentV1.Contains("kHash_Speed"));
    TE_CHECK(contentV1.Contains("kHash_on_ready"));

    // Hash-gate: calling again with identical AST should succeed without changing content
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(progV1, headerPath));
    TEString contentV1Again = TEFileSystem::ReadAllText(headerPath);
    TE_CHECK(contentV1 == contentV1Again);

    // Updating a property emits a new header with the new hash symbol
    const TEString srcV2 = "class HeroScript\n"
                           "    T_REGISTER_PROPERTY(float, MaxSpeed, 20.0)\n"
                           "    on_ready() {}\n";
    TScriptProgram progV2;
    TE_CHECK(TScriptParser::ValidateSource(srcV2, nullptr, &progV2));
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(progV2, headerPath));

    TEString contentV2 = TEFileSystem::ReadAllText(headerPath);
    TE_CHECK(contentV2.Contains("kHash_MaxSpeed"));
    TE_CHECK(contentV1 != contentV2);

    // Index header aggregator
    TEArray<TEString> headers;
    headers.Add("HeroScript.generated.hpp");
    const TEString indexPath = genDir / "GeneratedIndex.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateIndexHeader(headers, indexPath));
    TEString indexContent = TEFileSystem::ReadAllText(indexPath);
    TE_CHECK(indexContent.Contains("#include \"HeroScript.generated.hpp\""));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(HybridInterop, Reflection_PropertyHashSlotLookup)
{
    TEClass cls("HybridSlotTestClass", "", 0);
    cls.AddProperty(TEProperty("Health", "Float", 0, sizeof(float)));
    cls.AddProperty(TEProperty("MoveSpeed", "Float", sizeof(float), sizeof(float)));

    const uint64_t healthHash = TEHashId("Health");
    const uint64_t speedHash = TEHashId("MoveSpeed");
    const uint64_t missingHash = TEHashId("DoesNotExist");

    TE_CHECK_EQ(cls.FindPropertyIndexByHash(healthHash), 0);
    TE_CHECK_EQ(cls.FindPropertyIndexByHash(speedHash), 1);
    TE_CHECK_EQ(cls.FindPropertyIndexByHash(missingHash), -1);

    const TEProperty *p0 = cls.FindPropertyByIndex(0);
    const TEProperty *p1 = cls.FindPropertyByIndex(1);
    TE_CHECK(p0 != nullptr && p0->GetName() == "Health" && p0->GetNameHash() == healthHash);
    TE_CHECK(p1 != nullptr && p1->GetName() == "MoveSpeed" && p1->GetNameHash() == speedHash);
    TE_CHECK(cls.FindPropertyByIndex(2) == nullptr);
}

TE_TEST_CASE(HybridInterop, Reflection_UnregisterByOwnerIsolation)
{
    auto &reg = TEReflectionRegistry::Get();

    // Register Module A
    reg.SetRegistrationOwner("HybridTestModuleA");
    reg.SetRegistrationOwnerIsPlugin(true);
    reg.RegisterType(TEClass("HybridModAClass", "", 0));
    reg.RegisterStruct(TEStruct("HybridModAStruct"));
    reg.RegisterEnum(TEReflectedEnum("HybridModAEnum"));
    reg.SetRegistrationOwnerIsPlugin(false);

    // Register Module B
    reg.SetRegistrationOwner("HybridTestModuleB");
    reg.SetRegistrationOwnerIsPlugin(true);
    reg.RegisterType(TEClass("HybridModBClass", "", 0));
    reg.RegisterStruct(TEStruct("HybridModBStruct"));
    reg.RegisterEnum(TEReflectedEnum("HybridModBEnum"));
    reg.SetRegistrationOwnerIsPlugin(false);
    reg.SetRegistrationOwner("");

    TE_CHECK(reg.FindClass("HybridModAClass") != nullptr);
    TE_CHECK(reg.FindClass("HybridModBClass") != nullptr);

    // Unregister only Module A; Module B MUST stay intact
    reg.UnregisterByOwner("HybridTestModuleA");

    TE_CHECK(reg.FindClass("HybridModAClass") == nullptr);
    TE_CHECK(reg.FindStruct("HybridModAStruct") == nullptr);
    TE_CHECK(reg.FindEnum("HybridModAEnum") == nullptr);

    TE_CHECK(reg.FindClass("HybridModBClass") != nullptr);
    TE_CHECK(reg.FindStruct("HybridModBStruct") != nullptr);
    TE_CHECK(reg.FindEnum("HybridModBEnum") != nullptr);

    // Cleanup Module B
    reg.UnregisterByOwner("HybridTestModuleB");
    TE_CHECK(reg.FindClass("HybridModBClass") == nullptr);
}

TE_TEST_CASE(HybridInterop, PluginManager_ShadowCopyNonLocking)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_ShadowCopy";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    const TEString srcLib = tempDir / "FakeModule.bin";
    TE_CHECK(TEFileSystem::WriteAllText(srcLib, "v1-payload"));

    TEString shadowLib;
    TEString shadowPdb;
    TE_CHECK(PluginManager::CreateShadowLibraryCopy(srcLib, "FakeModule", shadowLib, &shadowPdb));
    TE_CHECK(!shadowLib.IsEmpty());
    TE_CHECK(TEFileSystem::Exists(shadowLib));
    TE_CHECK(TEFileSystem::ReadAllText(shadowLib) == "v1-payload");

    // Original file on disk must remain freely writable / replaceable
    TE_CHECK(TEFileSystem::WriteAllText(srcLib, "v2-payload"));
    TE_CHECK(TEFileSystem::ReadAllText(srcLib) == "v2-payload");
    TE_CHECK(TEFileSystem::ReadAllText(shadowLib) == "v1-payload");

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(HybridInterop, PluginManager_CreateUserPluginNativeAndHybrid)
{
    const TEString rootDir = "Artifacts/Intermediate/TempTest_HybridPlugins";
    TEFileSystem::RemoveAll(rootDir);
    TEFileSystem::CreateDirectories(rootDir);

    TEString nativeDesc;
    TE_CHECK(PluginManager::CreateUserPlugin(rootDir, "NativeDemoPlugin", "Dev", "Native plugin test", "Native", false,
                                             nativeDesc));
    TE_CHECK(TEFileSystem::Exists(nativeDesc));
    TE_CHECK(TEFileSystem::Exists(rootDir / "NativeDemoPlugin/Include/NativeDemoPlugin.hpp"));
    TE_CHECK(TEFileSystem::Exists(rootDir / "NativeDemoPlugin/Source/NativeDemoPlugin.cpp"));

    TEString hybridDesc;
    TE_CHECK(PluginManager::CreateUserPlugin(rootDir, "HybridDemoPlugin", "Dev", "Hybrid plugin test", "Hybrid", true,
                                             hybridDesc));
    TE_CHECK(TEFileSystem::Exists(hybridDesc));
    TE_CHECK(TEFileSystem::Exists(rootDir / "HybridDemoPlugin/Include/HybridDemoPlugin.hpp"));
    TE_CHECK(TEFileSystem::Exists(rootDir / "HybridDemoPlugin/Source/HybridDemoPlugin.cpp"));
    TE_CHECK(TEFileSystem::Exists(rootDir / "HybridDemoPlugin/Scripts/plugin_main.teasset"));
    TE_CHECK(TEFileSystem::Exists(rootDir / "HybridDemoPlugin/Components/HybridDemoPluginComponent.teasset"));

    TEFileSystem::RemoveAll(rootDir);
}

TE_TEST_CASE(HybridInterop, TScriptHeaderGen_AccessStaticReadOnlyAndTooltip)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_HeaderGenSpec";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    const TEString src =
        "class InteropHero\n"
        "    public:\n"
        "    static float GlobalScale = 2.0\n"
        "    float Health = 100.0\n"
        "    #[Tooltip = \"Performs server dash\", Server, Reliable]\n"
        "    void Dash() {}\n"
        "    private:\n"
        "    float SecretCode = 99.0\n"
        "    void HiddenFn() {}\n";

    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, nullptr, &prog));

    const TEString outHeader = tempDir / "InteropHero.generated.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(prog, outHeader));

    const TEString text = TEFileSystem::ReadAllText(outHeader);
    TE_CHECK(text.Contains("static float Get_GlobalScale()"));
    TE_CHECK(text.Contains("float Get_Health() const"));
    TE_CHECK(text.Contains("/// Performs server dash"));
    TE_CHECK(text.Contains("kNetBits_Dash"));
    TE_CHECK(!text.Contains("SecretCode"));
    TE_CHECK(!text.Contains("HiddenFn"));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(HybridInterop, TScriptAsset_RecompileSyncsReflectionAndSaveGeneratesHeader)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_ScriptAssetInterop";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    const TEString scriptPath = tempDir / "AutoSyncHero.teasset";
    TScriptAsset asset("class AutoSyncHero\n"
                       "    public:\n"
                       "    float MoveSpeed = 12.0\n"
                       "    void Boost() {}\n");
    TE_CHECK(asset.SaveToFile(scriptPath));
    TE_CHECK(asset.ASTValid);
    TE_CHECK(TEReflectionRegistry::Get().FindClass("AutoSyncHero") != nullptr);
    TE_CHECK(TEFileSystem::Exists(asset.GetGeneratedHeaderPath()));

    TEReflectionRegistry::Get().UnregisterTypesBySourcePath(scriptPath);
    TEFileSystem::RemoveAll(tempDir);
}

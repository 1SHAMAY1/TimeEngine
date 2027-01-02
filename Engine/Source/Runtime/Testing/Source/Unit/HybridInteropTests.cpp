#include "PreRequisites.h"
#include "Editor/Traits/DualViewTrait.hpp"
#include "EngineTypes/TETime.hpp"
#include "Plugin/CppClassScaffolder.hpp"
#include "Plugin/PluginManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TScriptAsset.hpp"
#include "TScriptHeaderGen.hpp"
#include "TScriptNodePalette.hpp"
#include "TScriptParser.hpp"
#include "Widgets/UINodeGraph.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(HybridInterop, TScriptHeaderGen_HashIdsAndIndexHeader)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_HybridInterop";
    const TEString genDir = tempDir / "Generated";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(genDir);

    const TEString srcV1 = "class HeroScript\n"
                           "    TE_PROPERTY(float, Speed, 10.0)\n"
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

    // Hash-gate: calling again with identical AST skips disk write (content & mtime unchanged)
    const uint64_t mtimeBefore = TEFileSystem::GetLastWriteTime(headerPath);
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(progV1, headerPath));
    const uint64_t mtimeAfter = TEFileSystem::GetLastWriteTime(headerPath);
    TE_CHECK_EQ(mtimeBefore, mtimeAfter);
    TEString contentV1Again = TEFileSystem::ReadAllText(headerPath);
    TE_CHECK(contentV1 == contentV1Again);

    // Updating a property emits a new header with the new hash symbol
    const TEString srcUpdated = "class HeroScript\n"
                                "    TE_PROPERTY(float, MaxSpeed, 20.0)\n"
                                "    on_ready() {}\n";
    TScriptProgram progUpdated;
    TE_CHECK(TScriptParser::ValidateSource(srcUpdated, nullptr, &progUpdated));
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(progUpdated, headerPath));

    TEString contentUpdated = TEFileSystem::ReadAllText(headerPath);
    TE_CHECK(contentUpdated.Contains("kHash_MaxSpeed"));
    TE_CHECK(contentV1 != contentUpdated);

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
    TE_CHECK(TEFileSystem::WriteAllText(srcLib, "initial-payload"));

    TEString shadowLib;
    TEString shadowPdb;
    TE_CHECK(PluginManager::CreateShadowLibraryCopy(srcLib, "FakeModule", shadowLib, &shadowPdb));
    TE_CHECK(!shadowLib.IsEmpty());
    TE_CHECK(TEFileSystem::Exists(shadowLib));
    TE_CHECK(TEFileSystem::ReadAllText(shadowLib) == "initial-payload");

    // Original file on disk must remain freely writable / replaceable
    TE_CHECK(TEFileSystem::WriteAllText(srcLib, "updated-payload"));
    TE_CHECK(TEFileSystem::ReadAllText(srcLib) == "updated-payload");
    TE_CHECK(TEFileSystem::ReadAllText(shadowLib) == "initial-payload");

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

    const TEString src = "class InteropHero\n"
                         "    public:\n"
                         "    static float GlobalScale = 2.0\n"
                         "    float Health = 100.0\n"
                         "    #[Tooltip = \"Performs server dash\", Server, Reliable]\n"
                         "    void Dash() {}\n";

    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, nullptr, &prog));

    const TEString outHeader = tempDir / "InteropHero.generated.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(prog, outHeader));

    const TEString text = TEFileSystem::ReadAllText(outHeader);
    TE_CHECK(text.Contains("static float Get_GlobalScale()"));
    TE_CHECK(text.Contains("float Get_Health() const"));
    TE_CHECK(text.Contains("/// Performs server dash"));
    TE_CHECK(text.Contains("kNetBits_Dash"));

    // True-ECS: private/protected sections must be rejected in TScript
    const TEString privateSrc = "class InteropHero\n"
                                "    private:\n"
                                "    float SecretCode = 99.0\n";
    TScriptDiagnostic privDiag;
    TE_CHECK(!TScriptParser::ValidateSource(privateSrc, &privDiag));
    TE_CHECK(privDiag.message.Contains("private"));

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

TE_TEST_CASE(HybridInterop, TScriptBenchmark_OnUpdateAndSnapshot)
{
    struct BenchActor
    {
        float Health = 100.0f;
        float Speed = 5.0f;
        int32_t Score = 0;
        bool Alive = true;
    };

    auto &reg = TEReflectionRegistry::Get();
    TEClass cls("TScriptBenchActor", "", sizeof(BenchActor));
    cls.AddProperty(TEProperty::MakeNative("Health", "Float", offsetof(BenchActor, Health), sizeof(float),
                                           &TEPropertyStringCodec<float>::ToStringAt,
                                           &TEPropertyStringCodec<float>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Speed", "Float", offsetof(BenchActor, Speed), sizeof(float),
                                           &TEPropertyStringCodec<float>::ToStringAt,
                                           &TEPropertyStringCodec<float>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Score", "Int", offsetof(BenchActor, Score), sizeof(int32_t),
                                           &TEPropertyStringCodec<int32_t>::ToStringAt,
                                           &TEPropertyStringCodec<int32_t>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Alive", "Bool", offsetof(BenchActor, Alive), sizeof(bool),
                                           &TEPropertyStringCodec<bool>::ToStringAt,
                                           &TEPropertyStringCodec<bool>::FromStringAt));
    reg.RegisterType(cls);

    const TEString src = "float accum = 0.0\n"
                         "int ticks = 0\n"
                         "on_update(float dt) {\n"
                         "    if (self.Alive) {\n"
                         "        accum += self.Speed * dt\n"
                         "        self.Health -= 0.01\n"
                         "        self.Score += 1\n"
                         "        ticks += 1\n"
                         "    }\n"
                         "}\n";
    TScriptAsset asset(src);
    TE_CHECK(asset.ASTValid);

    BenchActor actor;
    TScriptInterpreter interp;
    interp.LoadProgram(asset.GetSharedAST());
    interp.BindObject(&actor, "TScriptBenchActor");

    constexpr size_t kUpdateIters = 5000;
    const TETimePoint t0 = TETimePoint::Now();
    for (size_t i = 0; i < kUpdateIters; ++i)
        interp.DispatchUpdate(0.016f);
    const TETimePoint t1 = TETimePoint::Now();
    const double updateMs = (t1 - t0).AsMilliseconds();
    ctx.RecordBenchmark("TScript.on_update_5k", kUpdateIters, updateMs);

    TE_CHECK_EQ(actor.Score, static_cast<int32_t>(kUpdateIters));
    TE_CHECK_EQ(static_cast<int32_t>(interp.GetPropertyValue("ticks").AsNumber()), static_cast<int32_t>(kUpdateIters));

    constexpr size_t kSnapIters = 2000;
    const TETimePoint f0 = TETimePoint::Now();
    for (size_t i = 0; i < kSnapIters; ++i)
    {
        auto snap = interp.SnapshotSlots();
        interp.RestoreSlots(snap);
    }
    const TETimePoint f1 = TETimePoint::Now();
    const double slotSnapMs = (f1 - f0).AsMilliseconds();
    ctx.RecordBenchmark("TScript.SnapshotRestoreSlots_2k", kSnapIters, slotSnapMs);

    TE_CHECK(sizeof(TScriptValue) <= 64);
    TE_CORE_INFO("[TScriptBench] sizeof(TScriptValue)={0} sizeof(TEProperty)={1} on_update({2})={3}ms snapSlots={4}ms",
                 sizeof(TScriptValue), sizeof(TEProperty), kUpdateIters, updateMs, slotSnapMs);

    reg.UnregisterClass("TScriptBenchActor");
}

TE_TEST_CASE(HybridInterop, TScript_SafetyGuardsAndExecutionHook)
{
    // 1. Instruction / loop budget guard
    const TEString loopSrc = "on_ready() {\n"
                             "    var i = 0\n"
                             "    while (true) { i += 1 }\n"
                             "}\n";
    auto loopProg = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(loopSrc, nullptr, loopProg.get()));
    TScriptInterpreter loopInterp;
    loopInterp.SetMaxInstructions(150);
    loopInterp.LoadProgram(loopProg);
    loopInterp.DispatchReady();
    TE_CHECK(loopInterp.HasError());
    TE_CHECK(loopInterp.GetRuntimeError().Contains("Instruction budget"));

    // 2. Call stack depth guard
    const TEString recSrc = "void Spin() {\n"
                            "    Spin()\n"
                            "}\n"
                            "on_ready() { Spin() }\n";
    auto recProg = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(recSrc, nullptr, recProg.get()));
    TScriptInterpreter recInterp;
    recInterp.SetMaxCallDepth(16);
    recInterp.LoadProgram(recProg);
    recInterp.DispatchReady();
    TE_CHECK(recInterp.HasError());
    TE_CHECK(recInterp.GetRuntimeError().Contains("call stack depth"));

    // 3. Recursive function preserves caller parameter slots
    const TEString factSrc = "int Fact(int n) {\n"
                             "    if (n <= 1) { return 1 }\n"
                             "    return n * Fact(n - 1)\n"
                             "}\n";
    auto factProg = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(factSrc, nullptr, factProg.get()));
    TScriptInterpreter factInterp;
    int32_t hookCalls = 0;
    factInterp.SetExecutionHook(
        [&](const TEString &fn, int32_t)
        {
            if (fn == "Fact")
                ++hookCalls;
        });
    factInterp.LoadProgram(factProg);
    TEArray<TScriptValue> fArgs;
    fArgs.Add(TScriptValue::Number(5));
    TScriptValue factRes = factInterp.CallFunction("Fact", TESpan<const TScriptValue>(fArgs.Data(), fArgs.Num()));
    TE_CHECK(!factInterp.HasError());
    TE_CHECK_EQ(static_cast<int32_t>(factRes.AsNumber()), 120);
    TE_CHECK(hookCalls > 0);
}

TE_TEST_CASE(HybridInterop, TScript_MalformedFuzzSafety)
{
    TEString deepParens;
    for (int i = 0; i < 160; ++i)
        deepParens += "(";
    deepParens += "1";
    for (int i = 0; i < 160; ++i)
        deepParens += ")";
    const TEString deepSrc = "on_ready() { var x = " + deepParens + " }\n";

    const TEString cases[] = {"on_ready() { if (true) {",
                              "class Broken\n    private:\n    float Secret = 1.0\n",
                              "class Broken\n    protected:\n    void Hide() {}\n",
                              "on_ready() { var x = + * / ; }",
                              "on_ready() { switch () { case : } }",
                              "on_ready() { parallel { } }",
                              "@@@@ !!!! #### $$$$",
                              "on_ready() { var s = \"unterminated",
                              "on_ready() { return 1 / 0 + 5 % 0 }",
                              deepSrc};

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        TScriptDiagnostic diag;
        auto prog = CreateRef<TScriptProgram>();
        if (TScriptParser::ValidateSource(cases[i], &diag, prog.get()))
        {
            TScriptInterpreter interp;
            interp.SetMaxInstructions(500);
            interp.LoadProgram(prog);
            interp.DispatchReady();
        }
    }
    TE_CHECK(true);
}

TE_TEST_CASE(HybridInterop, TScript_DeterminismRewindAndZeroStringReflection)
{
    struct RewindActor
    {
        float Pos = 1.0f;
        int32_t Counter = 0;
        bool Active = true;
        TEString Name = "Hero";
        TEVector Vel = TEVector(1.0f, 2.0f, 3.0f);
    };

    auto &reg = TEReflectionRegistry::Get();
    TEClass cls("RewindTestActor", "", sizeof(RewindActor));
    cls.AddProperty(TEProperty::MakeNative("Pos", "Float", offsetof(RewindActor, Pos), sizeof(float),
                                           &TEPropertyStringCodec<float>::ToStringAt,
                                           &TEPropertyStringCodec<float>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Counter", "Int", offsetof(RewindActor, Counter), sizeof(int32_t),
                                           &TEPropertyStringCodec<int32_t>::ToStringAt,
                                           &TEPropertyStringCodec<int32_t>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Active", "Bool", offsetof(RewindActor, Active), sizeof(bool),
                                           &TEPropertyStringCodec<bool>::ToStringAt,
                                           &TEPropertyStringCodec<bool>::FromStringAt));
    cls.AddProperty(TEProperty::MakeNative("Name", "String", offsetof(RewindActor, Name), sizeof(TEString),
                                           &TEPropertyStringCodec<TEString>::ToStringAt,
                                           &TEPropertyStringCodec<TEString>::FromStringAt));
    cls.AddProperty(
        TEProperty::MakeNative("Vel", "Vector3", offsetof(RewindActor, Vel), sizeof(TEVector), nullptr, nullptr));
    TEFunctionDesc boostFn =
        ::MakeFunctionDesc("Boost", [](TESpan<const TScriptValue> args) -> TScriptValue
                           { return TScriptValue::Number(args.size() > 0 ? args[0].AsNumber() * 2.0 : 0.0); });
    boostFn.Name = "Boost";
    boostFn.Modifiers = TEMemberModifiers::Public(false);
    cls.AddMethod(boostFn);
    reg.RegisterType(cls);

    // Direct zero-string ReadAt / WriteAt check
    const TEClass *regCls = reg.FindClass("RewindTestActor");
    TE_CHECK(regCls != nullptr);
    RewindActor directActor;
    TScriptValue outPos, outVec, outName;
    TE_CHECK(regCls->FindProperty("Pos")->ReadAt(&directActor, outPos));
    TE_CHECK_EQ(static_cast<float>(outPos.AsNumber()), 1.0f);
    TE_CHECK(regCls->FindProperty("Vel")->ReadAt(&directActor, outVec));
    TE_CHECK_EQ(outVec.AsVec3().z, 3.0f);
    TE_CHECK(regCls->FindProperty("Name")->ReadAt(&directActor, outName));
    TE_CHECK_EQ(outName.AsStringRef(), "Hero");
    TE_CHECK(regCls->FindProperty("Pos")->WriteAt(&directActor, TScriptValue::Number(9.5)));
    TE_CHECK_EQ(directActor.Pos, 9.5f);

    // Base-class method exposed in TScriptNodePalette
    UINodeGraph graph;
    auto entries = TScriptNodePalette::BuildPalette({}, nullptr, "");
    bool foundMethod = false;
    for (size_t i = 0; i < entries.Num(); ++i)
    {
        if (entries[i].FactoryKey == "call:RewindTestActor.Boost")
        {
            foundMethod = true;
            auto node = TScriptNodePalette::CreateNodeFromEntry(graph, entries[i], TEVector2(0, 0));
            TE_CHECK(node != nullptr);
            break;
        }
    }
    TE_CHECK(foundMethod);

    // Rewind parity test across 100 ticks
    const TEString src = "float energy = 10.0\n"
                         "int step = 0\n"
                         "on_update(float dt) {\n"
                         "    if (self.Active) {\n"
                         "        energy += dt * 5.0\n"
                         "        step += 1\n"
                         "        self.Pos += dt * 2.0\n"
                         "        self.Counter += 1\n"
                         "    }\n"
                         "}\n";
    TScriptAsset asset(src);
    TE_CHECK(asset.ASTValid);
    TE_CHECK(asset.GetSharedAST() != nullptr);

    RewindActor actor;
    TScriptInterpreter interp;
    interp.LoadProgram(asset.GetSharedAST());
    interp.BindObject(&actor, "RewindTestActor");

    for (int i = 0; i < 50; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> snapSlots = interp.SnapshotSlots();
    const float snapPos = actor.Pos;
    const int32_t snapCounter = actor.Counter;

    for (int i = 0; i < 50; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> run1EndSlots = interp.SnapshotSlots();
    const float run1Pos = actor.Pos;
    const int32_t run1Counter = actor.Counter;

    // Rewind & replay identically
    interp.RestoreSlots(snapSlots);
    actor.Pos = snapPos;
    actor.Counter = snapCounter;
    for (int i = 0; i < 50; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> run2EndSlots = interp.SnapshotSlots();
    TE_CHECK_EQ(run1EndSlots.Num(), run2EndSlots.Num());
    for (size_t i = 0; i < run1EndSlots.Num(); ++i)
        TE_CHECK(run1EndSlots[i] == run2EndSlots[i]);
    TE_CHECK_EQ(actor.Pos, run1Pos);
    TE_CHECK_EQ(actor.Counter, run1Counter);

    // Parallel deterministic merge parity (sequential vs thread pool)
    const TEString parSrc = "int a = 0\n"
                            "int b = 0\n"
                            "on_ready() {\n"
                            "    parallel {\n"
                            "        branch { a = 7 }\n"
                            "        branch { b = 13 }\n"
                            "    }\n"
                            "}\n";
    auto parProg = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(parSrc, nullptr, parProg.get()));
    TScriptInterpreter pSeq, pPar;
    pSeq.SetForceSequentialParallel(true);
    pSeq.LoadProgram(parProg);
    pSeq.DispatchReady();
    pPar.LoadProgram(parProg);
    pPar.DispatchReady();
    TE_CHECK_EQ(pSeq.GetPropertyValue("a").AsNumber(), pPar.GetPropertyValue("a").AsNumber());
    TE_CHECK_EQ(pSeq.GetPropertyValue("b").AsNumber(), pPar.GetPropertyValue("b").AsNumber());

    reg.UnregisterClass("RewindTestActor");
}

TE_TEST_CASE(HybridInterop, TScriptHeaderGen_CompleteTypesTopLevelAndMultiAssetDir)
{
    // 1. Type mappings
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("Vector3"), "TEVector");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("TEVector"), "TEVector");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("ObjectRef"), "void *");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("Float", TEContainerKind::Array), "TEArray<float>");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("Int", TEContainerKind::Set), "TESet<int32_t>");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("String,Int", TEContainerKind::Map), "TEMap<TEString, int32_t>");
    TE_CHECK_EQ(TScriptHeaderGen::MapTypeToCpp("Float", TEContainerKind::Map), "TEMap<TEString, float>");

    // 2. Top-level ECS handlers + typed returnType + zero-string static ReadAt/WriteAt
    const TEString tempDir = "Artifacts/Intermediate/TempTest_HeaderGenP11";
    const TEString genDir = tempDir / "Generated";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(genDir);

    const TEString topSrc = "float Speed = 5.0\n"
                            "float ComputeBonus(float x) {\n"
                            "    return x * 2.0\n"
                            "}\n";
    TScriptProgram topProg;
    TE_CHECK(TScriptParser::ValidateSource(topSrc, nullptr, &topProg));
    const TEString topHeader = genDir / "FlatHero.generated.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(topProg, topHeader));
    const TEString topText = TEFileSystem::ReadAllText(topHeader);
    TE_CHECK(topText.Contains("class FlatHeroHandlersView"));
    TE_CHECK(topText.Contains("float Call_ComputeBonus("));
    TE_CHECK(topText.Contains("float Get_Speed() const"));

    const TEString staticSrc = "class StaticHero\n"
                               "    static float Scale = 1.0\n"
                               "    int ComputeScore() { return 42 }\n";
    TScriptProgram staticProg;
    TE_CHECK(TScriptParser::ValidateSource(staticSrc, nullptr, &staticProg));
    const TEString staticHeader = genDir / "StaticHero.generated.hpp";
    TE_CHECK(TScriptHeaderGen::GenerateForProgram(staticProg, staticHeader));
    const TEString staticText = TEFileSystem::ReadAllText(staticHeader);
    TE_CHECK(staticText.Contains("p->ReadAt(nullptr, v)"));
    TE_CHECK(staticText.Contains("p->WriteAt(nullptr, sv)"));
    TE_CHECK(!staticText.Contains("ToString("));
    TE_CHECK(!staticText.Contains("FromString("));
    TE_CHECK(staticText.Contains("int32_t Call_ComputeScore("));

    // 3. GenerateForDirectory scans all DualViewTrait types & strips editor sections
    const TEString assetsDir = tempDir / "Assets";
    TEFileSystem::CreateDirectories(assetsDir);
    TEFileSystem::WriteAllText(assetsDir / "GmTest.teasset",
                               "GameManager: GmTest\n---TSCRIPT---\nfloat TimeLeft = 60.0\non_ready() {}\n"
                               "---VARIABLES---\nVar: TimeLeft|float|60.0\n---GRAPH_LAYOUT---\nNODE|on_ready|0|0\n");
    TEFileSystem::WriteAllText(assetsDir / "SoundTest.teasset",
                               "SoundSynth: SoundTest\n---TSCRIPT---\non_update(float dt) {}\n");
    TEFileSystem::WriteAllText(assetsDir / "IgnoreMe.teasset", "DataAsset: IgnoreMe\nKey: Val\n");

    TEArray<TEString> generated;
    TE_CHECK(TScriptHeaderGen::GenerateForDirectory(assetsDir, genDir / "DirOut", &generated));
    TE_CHECK_EQ(generated.Num(), static_cast<size_t>(2));
    TE_CHECK(TEFileSystem::Exists(genDir / "DirOut" / "GmTest.generated.hpp"));
    TE_CHECK(TEFileSystem::Exists(genDir / "DirOut" / "SoundTest.generated.hpp"));
    TE_CHECK(!TEFileSystem::Exists(genDir / "DirOut" / "IgnoreMe.generated.hpp"));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(HybridInterop, TScript_RejectsLegacyRegisterProperty)
{
    const TEString legacySrc = "class OldScript\n"
                               "    T_REGISTER_PROPERTY(float, Speed, 5.0)\n"
                               "    on_ready() {}\n";
    TScriptProgram prog;
    TScriptDiagnostic diag;
    TE_CHECK(!TScriptParser::ValidateSource(legacySrc, &diag, &prog));
    TE_CHECK(!diag.message.empty());

    const TEString modernSrc = "class NewScript\n"
                               "    TE_PROPERTY(float, Speed, 5.0)\n"
                               "    on_ready() {}\n";
    TE_CHECK(TScriptParser::ValidateSource(modernSrc, nullptr, &prog));
}

TE_TEST_CASE(HybridInterop, CppClassScaffolder_ValidationBootstrapAndKinds)
{
    // 1. Identifier validation
    TE_CHECK(CppClassScaffolder::IsValidIdentifier("MyPlayerComponent"));
    TE_CHECK(CppClassScaffolder::IsValidIdentifier("_Helper2"));
    TE_CHECK(!CppClassScaffolder::IsValidIdentifier(""));
    TE_CHECK(!CppClassScaffolder::IsValidIdentifier("1BadStart"));
    TE_CHECK(!CppClassScaffolder::IsValidIdentifier("Bad-Name"));
    TE_CHECK(!CppClassScaffolder::IsValidIdentifier("class"));

    const TEString projDir = "Artifacts/Intermediate/TempTest_CppScaffolder";
    TEFileSystem::RemoveAll(projDir);
    TEFileSystem::CreateDirectories(projDir);
    const TEString teprojPath = projDir / "TestProj.teproj";
    TEFileSystem::WriteAllText(teprojPath, "Name: TestProj\nVersion: 1.0.0\n");

    // 2. Scaffold Component (should auto-bootstrap Source/TestProjModule.{hpp,cpp} & update .teproj)
    CppClassScaffoldRequest compReq;
    compReq.TargetRootDir = projDir;
    compReq.ModuleName = "TestProj";
    compReq.ClassName = "HeroStatsComponent";
    compReq.Kind = ECppClassKind::Component;
    compReq.PublicLayout = true;
    compReq.SubFolder = "Gameplay";
    compReq.TeprojPath = teprojPath;
    compReq.TemplatesDir = "Resources/Templates/CppClasses";

    CppClassScaffoldResult compRes;
    TE_CHECK(CppClassScaffolder::Scaffold(compReq, compRes));
    TE_CHECK(compRes.Success);
    TE_CHECK(compRes.BootstrappedModule);
    TE_CHECK(TEFileSystem::Exists(projDir / "Source/TestProjModule.cpp"));
    TE_CHECK(TEFileSystem::Exists(projDir / "Include/Gameplay/HeroStatsComponent.hpp"));
    TE_CHECK(TEFileSystem::Exists(projDir / "Source/Gameplay/HeroStatsComponent.cpp"));
    TE_CHECK(TEFileSystem::ReadAllText(teprojPath).Contains("SourceModule: true"));

    // 3. Reject duplicate file collision
    CppClassScaffoldResult dupRes;
    TE_CHECK(!CppClassScaffolder::Scaffold(compReq, dupRes));
    TE_CHECK(!dupRes.Success);

    // 4. Scaffold header-only Struct & Enum
    CppClassScaffoldRequest structReq;
    structReq.TargetRootDir = projDir;
    structReq.ModuleName = "TestProj";
    structReq.ClassName = "DamagePacket";
    structReq.Kind = ECppClassKind::Struct;
    structReq.TemplatesDir = "Resources/Templates/CppClasses";
    CppClassScaffoldResult structRes;
    TE_CHECK(CppClassScaffolder::Scaffold(structReq, structRes));
    TE_CHECK(!structRes.BootstrappedModule);
    TE_CHECK(TEFileSystem::Exists(projDir / "Source/DamagePacket.hpp"));
    TE_CHECK(structRes.SourcePath.IsEmpty());

    CppClassScaffoldRequest enumReq;
    enumReq.TargetRootDir = projDir;
    enumReq.ModuleName = "TestProj";
    enumReq.ClassName = "EFaction";
    enumReq.Kind = ECppClassKind::Enum;
    enumReq.TemplatesDir = "Resources/Templates/CppClasses";
    CppClassScaffoldResult enumRes;
    TE_CHECK(CppClassScaffolder::Scaffold(enumReq, enumRes));
    TE_CHECK(TEFileSystem::Exists(projDir / "Source/EFaction.hpp"));
    TE_CHECK(TEFileSystem::ReadAllText(projDir / "Source/EFaction.hpp").Contains("enum class EFaction"));

    TEFileSystem::RemoveAll(projDir);
}

TE_TEST_CASE(HybridInterop, PluginManager_RealPluginShadowHotReload)
{
    const TEString targetPlugin = "IKPlugin";
    const auto &loaded = PluginManager::GetLoadedPlugins();
    TEString libPath;
    for (size_t i = 0; i < loaded.Num(); ++i)
    {
        if (loaded[i].Name == targetPlugin)
        {
            libPath = loaded[i].LibraryPath;
            break;
        }
    }
    TE_CHECK(!libPath.IsEmpty());
    TE_CHECK(TEFileSystem::Exists(libPath));
    if (libPath.IsEmpty() || !TEFileSystem::Exists(libPath))
        return;

    // 1. Original library on disk must stay unlocked/writable while loaded via shadow copy
    const TEString tempDir = "Artifacts/Intermediate/TempTest_RealHotReload";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);
    const TEString backupPath = tempDir / "IKPlugin.bak";
    TE_CHECK(TEFileSystem::CopyFile(libPath, backupPath, true));
    TE_CHECK(TEFileSystem::CopyFile(backupPath, libPath, true));

    // 2. Reflection generation increments on unload + shadow reload and types remain intact
    auto &reg = TEReflectionRegistry::Get();
    TE_CHECK(reg.FindClass("IKChain2DComponent") != nullptr);
    TE_CHECK(reg.FindClass("IKTarget2DComponent") != nullptr);
    const uint64_t genBefore = reg.GetGeneration();

    TE_CHECK(PluginManager::ReloadNativePlugin(targetPlugin));
    TE_CHECK(PluginManager::IsPluginLoaded(targetPlugin));

    const uint64_t genAfter = reg.GetGeneration();
    TE_CHECK(genAfter > genBefore);
    TE_CHECK(reg.FindClass("IKChain2DComponent") != nullptr);
    TE_CHECK(reg.FindClass("IKTarget2DComponent") != nullptr);

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(HybridInterop, HybridInterop_HotReloadPreservesTScriptRewind)
{
    const TEString targetPlugin = "IKPlugin";
    TE_CHECK(PluginManager::IsPluginLoaded(targetPlugin));
    if (!PluginManager::IsPluginLoaded(targetPlugin))
        return;

    const TEString src = "float pos = 2.0\n"
                         "int tick = 0\n"
                         "on_update(float dt) {\n"
                         "    pos += dt * 10.0\n"
                         "    tick += 1\n"
                         "}\n";
    TScriptAsset asset(src);
    TE_CHECK(asset.ASTValid);
    TE_CHECK(asset.GetSharedAST() != nullptr);

    TScriptInterpreter interp;
    interp.LoadProgram(asset.GetSharedAST());

    for (int i = 0; i < 40; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> snapSlots = interp.SnapshotSlots();

    for (int i = 0; i < 40; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> run1EndSlots = interp.SnapshotSlots();

    // Hot-reload a real native plugin mid-simulation
    const uint64_t genBefore = TEReflectionRegistry::Get().GetGeneration();
    TE_CHECK(PluginManager::ReloadNativePlugin(targetPlugin));
    TE_CHECK(PluginManager::IsPluginLoaded(targetPlugin));
    TE_CHECK(TEReflectionRegistry::Get().GetGeneration() > genBefore);

    // Restore pre-reload snapshot and confirm bit-exact replay determinism
    interp.RestoreSlots(snapSlots);
    for (int i = 0; i < 40; ++i)
        interp.DispatchUpdate(0.016f);
    const TEArray<TScriptValue> run2EndSlots = interp.SnapshotSlots();

    TE_CHECK_EQ(run1EndSlots.Num(), run2EndSlots.Num());
    for (size_t i = 0; i < run1EndSlots.Num(); ++i)
        TE_CHECK(run1EndSlots[i] == run2EndSlots[i]);
}

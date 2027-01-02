#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptReflectionSync.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptSyntaxHighlighter.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "Reflection/TEReflection.hpp"
#include "ComponentRegistry.hpp"
#include "TransformComponent.hpp"

TE_TEST_CASE(TScriptIDE, ParserDiagnosticsForInvalidClassAndBareIdentifier)
{
    // 1. Invalid class-body token ('sada')
    TEString badClassBody = "class TestComp\n"
                            "    on_ready() {\n"
                            "    }\n"
                            "    sada\n";
    auto diags1 = TScriptAutoComplete::ValidateTScript(badClassBody);
    TE_CHECK(!diags1.IsEmpty());
    TE_CHECK_EQ(diags1[0].Line, 4);
    TE_CHECK(diags1[0].Column >= 1);
    TE_CHECK(diags1[0].Length >= 1);
    TE_CHECK(!diags1[0].Message.IsEmpty());

    // 2. Bare identifier inside function ('asd')
    TEString badStmt = "class TestComp\n"
                       "    on_update(float dt) {\n"
                       "        asd\n"
                       "    }\n";
    auto diags2 = TScriptAutoComplete::ValidateTScript(badStmt);
    TE_CHECK(!diags2.IsEmpty());
    TE_CHECK_EQ(diags2[0].Line, 3);
    TE_CHECK(diags2[0].Column >= 1);
    TE_CHECK(!diags2[0].Suggestion.IsEmpty());

    // 3. Valid custom typed & untyped methods
    TEString validScript = "class TestComp\n"
                           "    on_ready() {\n"
                           "        my_helper()\n"
                           "    }\n"
                           "    void my_helper() {\n"
                           "        TE_CORE_INFO(\"Hello\")\n"
                           "    }\n";
    auto diags3 = TScriptAutoComplete::ValidateTScript(validScript);
    TE_CHECK(diags3.IsEmpty());
}

TE_TEST_CASE(TScriptIDE, AutoCompleteLocalReflectionAndComponents)
{
    // Register a test function in TEReflectionRegistry
    TEReflectionRegistry::Get().RegisterFunction("TestAPI.Ping", [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                 { return TScriptValue(); });

    TEString source = "class TestComp\n"
                      "    float moveSpeed = 10.0\n"
                      "    void my_custom_fn(int count)\n"
                      "    {\n"
                      "    }\n";

    // Local multi-line function
    auto fnCompletions = TScriptAutoComplete::GetCodeCompletions("my_cus", "        my_cus", source);
    bool foundCustomFn = false;
    for (const auto &c : fnCompletions)
    {
        if (c.Label == "my_custom_fn")
        {
            foundCustomFn = true;
            break;
        }
    }
    TE_CHECK(foundCustomFn);

    // Local variable & parameter
    auto varCompletions = TScriptAutoComplete::GetCodeCompletions("moveSp", "        moveSp", source);
    bool foundVar = false;
    for (const auto &c : varCompletions)
    {
        if (c.Label == "moveSpeed")
        {
            foundVar = true;
            break;
        }
    }
    TE_CHECK(foundVar);

    // Dotted TEReflectionRegistry function
    auto apiCompletions = TScriptAutoComplete::GetCodeCompletions("TestAPI.", "        TestAPI.", source);
    bool foundApi = false;
    for (const auto &c : apiCompletions)
    {
        if (c.Label == "TestAPI.Ping")
        {
            foundApi = true;
            break;
        }
    }
    TE_CHECK(foundApi);

    // ComponentRegistry type recognition in highlighter (TransformComponent registered by TEHT)
    TE_CHECK(TScriptSyntaxHighlighter::IsType("TransformComponent"));
    TE_CHECK(TScriptSyntaxHighlighter::IsGlobalAPI("TestAPI"));
}

TE_TEST_CASE(TScriptIDE, UICodeEditDiagnosticsAndUndoRedo)
{
    UICodeEdit edit("##TestCodeEdit");
    edit.SetLanguage(ECodeLanguage::TScript);
    edit.SetText("line1");
    edit.SetCursor(0, 5);
    edit.InsertTextAtCursor("_added");
    TE_CHECK_EQ(edit.GetText(), TEString("line1_added"));

    edit.Undo();
    TE_CHECK_EQ(edit.GetText(), TEString("line1"));

    edit.Redo();
    TE_CHECK_EQ(edit.GetText(), TEString("line1_added"));

    CodeDiagnostic diag;
    diag.Line = 1;
    diag.Column = 2;
    diag.Length = 4;
    diag.Message = "Unexpected token";
    diag.Suggestion = "Check syntax";
    TEArray<CodeDiagnostic> diags;
    diags.Add(diag);
    edit.SetDiagnostics(diags);

    TE_CHECK_EQ(edit.GetDiagnostics().Num(), (size_t)1);
    TE_CHECK_EQ(edit.GetErrorLine(), 1);
    TE_CHECK(edit.GetErrorMessage().Contains("Unexpected token"));

    edit.ClearDiagnostics();
    TE_CHECK(edit.GetDiagnostics().IsEmpty());
    TE_CHECK_EQ(edit.GetErrorLine(), 0);
}

TE_TEST_CASE(TScriptIDE, ReflectionRegistryPluginUnloadPreservesStaticEntries)
{
    const TEString testOwner = "TestDynamicPlugin_Unload";
    TEReflectionRegistry::Get().RegisterFunction(
        "StaticEngine.KeepMe", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });

    TEReflectionRegistry::Get().SetRegistrationOwner(testOwner);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().RegisterFunction(
        "DynamicPlugin.UnloadMe", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
    TEReflectionRegistry::Get().SetRegistrationOwner("");

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.KeepMe") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.UnloadMe") != nullptr);

    TEReflectionRegistry::Get().UnregisterByOwner(testOwner);

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.KeepMe") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.UnloadMe") == nullptr);
}

TE_TEST_CASE(TScriptIDE, ReflectionRegistryConcurrentPluginOwnershipIsolation)
{
    const TEString testOwner = "TestDynamicPlugin_Concurrent";
    TEReflectionRegistry::Get().RegisterFunction("StaticEngine.ConcurrentKeep",
                                                 [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                 { return TScriptValue(); });

    TEAtomic<bool> threadAEntered{false};
    TEAtomic<bool> threadBExited{false};

    TEThread threadA(
        [&]()
        {
            TEReflectionRegistry::Get().SetRegistrationOwner(testOwner);
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
            threadAEntered.store(true);
            while (!threadBExited.load())
            {
                TEYieldThread();
            }
            TE_CHECK(TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());
            TEReflectionRegistry::Get().RegisterFunction("DynamicPlugin.ThreadA",
                                                         [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                         { return TScriptValue(); });
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
            TEReflectionRegistry::Get().SetRegistrationOwner("");
            TE_CHECK(!TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());
        });

    TEThread threadB(
        [&]()
        {
            while (!threadAEntered.load())
            {
                TEYieldThread();
            }
            TEReflectionRegistry::Get().SetRegistrationOwner(testOwner);
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
            TEReflectionRegistry::Get().RegisterFunction("DynamicPlugin.ThreadB",
                                                         [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                         { return TScriptValue(); });
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
            TEReflectionRegistry::Get().SetRegistrationOwner("");
            threadBExited.store(true);
        });

    threadA.join();
    threadB.join();

    // Verify nested scopes on the same thread
    TEReflectionRegistry::Get().SetRegistrationOwner(testOwner);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
    TE_CHECK(TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());
    TEReflectionRegistry::Get().RegisterFunction(
        "DynamicPlugin.Nested", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
    TEReflectionRegistry::Get().SetRegistrationOwner("");
    TE_CHECK(!TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.ConcurrentKeep") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadA") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadB") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.Nested") != nullptr);

    TEReflectionRegistry::Get().UnregisterByOwner(testOwner);

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.ConcurrentKeep") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadA") == nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadB") == nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.Nested") == nullptr);
}

TE_TEST_CASE(TScriptIDE, ValidateSourceAndEditorTemplates)
{
    TEString gameManagerTemplate = "class GameRuleManager\n\n"
                                   "    on_ready() {\n"
                                   "        TE_CORE_INFO(\"Game Manager initialized.\");\n"
                                   "    }\n";
    TScriptDiagnostic gmDiag;
    TScriptProgram gmProgram;
    TE_CHECK(TScriptParser::ValidateSource(gameManagerTemplate, &gmDiag, &gmProgram));
    TE_CHECK_EQ(gmProgram.classes.Num(), (size_t)1);

    TEString playerTemplate = "class PlayerController\n\n"
                              "    on_ready() {\n"
                              "        TE_CORE_INFO(\"Player ready.\");\n"
                              "    }\n\n"
                              "    on_update(float dt) {\n"
                              "    }\n";
    TScriptDiagnostic playerDiag;
    TScriptProgram playerProgram;
    TE_CHECK(TScriptParser::ValidateSource(playerTemplate, &playerDiag, &playerProgram));
    TE_CHECK_EQ(playerProgram.classes.Num(), (size_t)1);
}

TE_TEST_CASE(TScriptIDE, ClassBodyAccessRegionKeywords)
{
    TEString validPublic = "class SectionedComp\n"
                           "    public:\n"
                           "    float speed = 5.0\n"
                           "    on_ready() {\n"
                           "    }\n";
    TScriptDiagnostic diag;
    TE_CHECK(TScriptParser::ValidateSource(validPublic, &diag));

    TEString privateRejected = "class SectionedComp\n"
                               "    private:\n"
                               "    int internalState = 0\n";
    TScriptDiagnostic privDiag;
    TE_CHECK(!TScriptParser::ValidateSource(privateRejected, &privDiag));
    TE_CHECK(privDiag.message.Contains("private"));

    TEString protectedRejected = "class SectionedComp\n"
                                 "    protected:\n"
                                 "    on_ready() {\n"
                                 "    }\n";
    TScriptDiagnostic protDiag;
    TE_CHECK(!TScriptParser::ValidateSource(protectedRejected, &protDiag));
    TE_CHECK(protDiag.message.Contains("protected"));

    TEString topLevelPrivateRejected = "private:\n"
                                       "on_ready() {}\n";
    TScriptDiagnostic topPrivDiag;
    TE_CHECK(!TScriptParser::ValidateSource(topLevelPrivateRejected, &topPrivDiag));

    auto hasCompletion = [](const TEString &prefix, const TEString &expected) -> bool
    {
        auto items = TScriptAutoComplete::GetCodeCompletions(prefix, "    " + prefix, "");
        for (const auto &item : items)
        {
            if (item.Label == expected)
                return true;
        }
        return false;
    };

    TE_CHECK(hasCompletion("pub", "public:"));
    TE_CHECK(!hasCompletion("pri", "private:"));
    TE_CHECK(!hasCompletion("pro", "protected:"));
}

TE_TEST_CASE(ReflectionTypes, EngineContainersAndTScriptRoundTrip)
{
    TEArray<int32_t> arr;
    arr.Add(10);
    arr.Add(20);
    arr.Add(30);
    TScriptValue svArr = TEValueConverter<TEArray<int32_t>>::ToValue(arr);
    TE_CHECK(svArr.IsArray());
    TEArray<int32_t> backArr = TEValueConverter<TEArray<int32_t>>::FromValue(svArr);
    TE_CHECK_EQ(backArr.Num(), (size_t)3);
    TE_CHECK_EQ(backArr[1], 20);

    TEMap<TEString, int32_t> map;
    map["hp"] = 100;
    map["mp"] = 50;
    TScriptValue svMap = TEValueConverter<TEMap<TEString, int32_t>>::ToValue(map);
    TE_CHECK(svMap.IsMap());
    TE_CHECK(svMap.MapContains(TScriptValue::String("hp")));
    TEMap<TEString, int32_t> backMap = TEValueConverter<TEMap<TEString, int32_t>>::FromValue(svMap);
    TE_CHECK_EQ(backMap["mp"], 50);

    TESet<TEString> set;
    set.Add("Fire");
    set.Add("Ice");
    TScriptValue svSet = TEValueConverter<TESet<TEString>>::ToValue(set);
    TE_CHECK(svSet.IsSet());
    TE_CHECK(svSet.SetContains(TScriptValue::String("Fire")));
    TE_CHECK(!svSet.SetAdd(TScriptValue::String("Fire")));
    TESet<TEString> backSet = TEValueConverter<TESet<TEString>>::FromValue(svSet);
    TE_CHECK_EQ(backSet.Num(), (size_t)2);

    TScriptValue v3 = TEValueConverter<TEVector>::ToValue(TEVector(1.0f, 2.0f, 3.0f));
    TE_CHECK(v3.IsVec3());
    TE_CHECK_EQ(TEValueConverter<TEVector>::FromValue(v3).z, 3.0f);

    TScriptValue assetRef = TScriptValue::AssetRef(42ULL, 7u);
    TE_CHECK(assetRef.IsAssetRef());
    TE_CHECK_EQ(assetRef.AsHandle().id, 42ULL);

    // Verify free-list ID recycling on unregister + re-register
    auto &reg = TEReflectionRegistry::Get();
    TEStruct tempStruct("TempRecycleStruct", "", 8, TETypeSource::TScript, "temp://recycle.teasset");
    reg.RegisterStruct(tempStruct);
    TETypeId id1 = reg.FindTypeId("TempRecycleStruct");
    TE_CHECK(id1 != TE_INVALID_TYPE_ID);
    reg.UnregisterTypesBySourcePath("temp://recycle.teasset");
    TE_CHECK_EQ(reg.FindTypeId("TempRecycleStruct"), TE_INVALID_TYPE_ID);
    TEStruct tempStruct2("TempRecycleStruct2", "", 8, TETypeSource::TScript, "temp://recycle2.teasset");
    reg.RegisterStruct(tempStruct2);
    TETypeId id2 = reg.FindTypeId("TempRecycleStruct2");
    TE_CHECK_EQ(id2, id1);
    reg.UnregisterTypesBySourcePath("temp://recycle2.teasset");

    // Verify TEInlineBitset inline fast-path and >64 promotion
    TEInlineBitset bits;
    bits.SetBit(3);
    bits.SetBit(63);
    bits.SetBit(130);
    TE_CHECK(bits.TestBit(3));
    TE_CHECK(bits.TestBit(63));
    TE_CHECK(bits.TestBit(130));
    TE_CHECK(!bits.TestBit(64));
    TEArray<uint32_t> seen;
    bits.ConsumeSetBits([&](uint32_t b) { seen.Add(b); });
    TE_CHECK_EQ(seen.Num(), (size_t)3);
    TE_CHECK_EQ(seen[0], 3u);
    TE_CHECK_EQ(seen[1], 63u);
    TE_CHECK_EQ(seen[2], 130u);
    TE_CHECK(!bits.IsAnySet());
}

TE_TEST_CASE(TScriptIDE, PerClassBindingVisibilityAndStaticCalls)
{
    struct NativeTestActor
    {
        float PublicHealth = 100.0f;
        float ProtectedArmor = 25.0f;
        float PrivateSecret = 999.0f;
        float Score = 0.0f;
    };

    auto &reg = TEReflectionRegistry::Get();

    TEClass nativeCls("NativeTestActor", "", sizeof(NativeTestActor));
    nativeCls.AddProperty(TEProperty::MakeNative("PublicHealth", "Float", offsetof(NativeTestActor, PublicHealth),
                                                 sizeof(float), &TEPropertyStringCodec<float>::ToStringAt,
                                                 &TEPropertyStringCodec<float>::FromStringAt));
    nativeCls.AddProperty(TEProperty::MakeNative("ProtectedArmor", "Float", offsetof(NativeTestActor, ProtectedArmor),
                                                 sizeof(float), &TEPropertyStringCodec<float>::ToStringAt,
                                                 &TEPropertyStringCodec<float>::FromStringAt));
    nativeCls.AddProperty(TEProperty::MakeNative("PrivateSecret", "Float", offsetof(NativeTestActor, PrivateSecret),
                                                 sizeof(float), &TEPropertyStringCodec<float>::ToStringAt,
                                                 &TEPropertyStringCodec<float>::FromStringAt));

    TEFunctionDesc addScoreFn;
    addScoreFn.Name = "AddScore";
    addScoreFn.Flags = TEFunc_ScriptCallable;
    addScoreFn.Modifiers = TEMemberModifiers::Public();
    addScoreFn.Thunk = [](void *inst, TESpan<const TScriptValue> args) -> TScriptValue
    {
        auto *actor = static_cast<NativeTestActor *>(inst);
        if (actor && args.size() >= 1)
            actor->Score += static_cast<float>(args[0].AsNumber());
        return TScriptValue::Number(actor ? static_cast<double>(actor->Score) : 0.0);
    };
    nativeCls.AddMethod(addScoreFn);

    TEFunctionDesc publicHelperFn;
    publicHelperFn.Name = "PublicHelper";
    publicHelperFn.Flags = TEFunc_ScriptCallable;
    publicHelperFn.Modifiers = TEMemberModifiers::Public();
    publicHelperFn.Thunk = [](void *, TESpan<const TScriptValue>) -> TScriptValue
    { return TScriptValue::Number(777.0); };
    nativeCls.AddMethod(publicHelperFn);

    TEFunctionDesc staticDoubleFn;
    staticDoubleFn.Name = "StaticDouble";
    staticDoubleFn.Flags = TEFunc_ScriptCallable;
    staticDoubleFn.Modifiers = TEMemberModifiers::Public(true);
    staticDoubleFn.Thunk = [](void *, TESpan<const TScriptValue> args) -> TScriptValue
    { return TScriptValue::Number(args.size() >= 1 ? args[0].AsNumber() * 2.0 : 0.0); };
    nativeCls.AddMethod(staticDoubleFn);

    reg.RegisterType(nativeCls);

    // Stateless TFunctionLibrary-style global static function (callable without any reference)
    reg.RegisterFunction("TestLib.Triple", [](void *, TESpan<const TScriptValue> args) -> TScriptValue
                         { return TScriptValue::Number(args.size() >= 1 ? args[0].AsNumber() * 3.0 : 0.0); });

    TEString scriptSrc = "class DerivedActor : NativeTestActor\n"
                         "    public:\n"
                         "    float bonus = 5.0\n"
                         "    on_ready() {\n"
                         "        self.PublicHealth = 80.0\n"
                         "        self.ProtectedArmor += 15.0\n"
                         "        self.PrivateSecret = 1.0\n"
                         "        float s = self.AddScore(12.0)\n"
                         "        float p = self.PublicHelper()\n"
                         "        float d = NativeTestActor.StaticDouble(21.0)\n"
                         "        float t = TestLib.Triple(7.0)\n"
                         "    }\n";

    auto program = CreateRef<TScriptProgram>();
    TScriptDiagnostic diag;
    TE_CHECK(TScriptParser::ValidateSource(scriptSrc, &diag, program.get()));
    TScriptReflectionSync::RegisterProgram(*program, "temp://derived_actor.teasset");

    NativeTestActor nativeInst;
    TScriptInterpreter interp;
    interp.LoadProgram(program);
    interp.BindObject(&nativeInst, "NativeTestActor");

    TE_CHECK(interp.IsA("NativeTestActor"));

    interp.DispatchReady();

    TE_CHECK_EQ(nativeInst.PublicHealth, 80.0f);
    TE_CHECK_EQ(nativeInst.ProtectedArmor, 40.0f);
    // True-ECS: all reflected properties and methods are public
    TE_CHECK_EQ(nativeInst.PrivateSecret, 1.0f);
    TE_CHECK_EQ(nativeInst.Score, 12.0f);
    TE_CHECK_EQ(interp.GetPropertyValue("s").AsNumber(), 12.0);
    TE_CHECK_EQ(interp.GetPropertyValue("p").AsNumber(), 777.0);
    // Class-scoped static call & global TFunctionLibrary static call
    TE_CHECK_EQ(interp.GetPropertyValue("d").AsNumber(), 42.0);
    TE_CHECK_EQ(interp.GetPropertyValue("t").AsNumber(), 21.0);

    TScriptReflectionSync::UnregisterAsset("temp://derived_actor.teasset");
}

TE_TEST_CASE(TScriptIDE, TScript_StaticPropertiesAndAccessModifiers)
{
    static float s_Gravity = 9.8f;
    static float s_PrivateKey = 42.0f;
    static float s_ConstMax = 100.0f;
    s_Gravity = 9.8f;
    s_PrivateKey = 42.0f;

    auto &reg = TEReflectionRegistry::Get();
    TEClass physCls("StaticTestPhysics", "", 0);
    TEProperty gravityProp =
        TEProperty::MakeNative("Gravity", "Float", 0, sizeof(float), &TEPropertyStringCodec<float>::ToStringAt,
                               &TEPropertyStringCodec<float>::FromStringAt, &s_Gravity);
    gravityProp.SetModifiers(TEMemberModifiers::Public(true));
    physCls.AddProperty(TEMove(gravityProp));

    TEProperty privateKeyProp =
        TEProperty::MakeNative("PrivateKey", "Float", 0, sizeof(float), &TEPropertyStringCodec<float>::ToStringAt,
                               &TEPropertyStringCodec<float>::FromStringAt, &s_PrivateKey);
    privateKeyProp.SetModifiers(TEMemberModifiers::Public(true));
    physCls.AddProperty(TEMove(privateKeyProp));

    TEProperty maxSpeedProp = TEProperty::MakeNative("MaxSpeed", "Float", 0, sizeof(float),
                                                     &TEPropertyStringCodec<float>::ToStringAt, nullptr, &s_ConstMax);
    maxSpeedProp.SetModifiers(TEMemberModifiers::Public(true));
    maxSpeedProp.SetEditability(TEPropertyEditability::ReadOnly);
    physCls.AddProperty(TEMove(maxSpeedProp));
    reg.RegisterType(physCls);

    TEString scriptSrc = "class StaticUser\n"
                         "    public:\n"
                         "    static float LocalCount = 3.0\n"
                         "    on_ready() {\n"
                         "        float g0 = StaticTestPhysics.Gravity\n"
                         "        StaticTestPhysics.Gravity = 20.0\n"
                         "        float pk = StaticTestPhysics.PrivateKey\n"
                         "        StaticTestPhysics.PrivateKey = 1.0\n"
                         "        StaticTestPhysics.MaxSpeed = 999.0\n"
                         "    }\n";

    auto prog = CreateRef<TScriptProgram>();
    TScriptDiagnostic diag;
    TE_CHECK(TScriptParser::ValidateSource(scriptSrc, &diag, prog.get()));
    TScriptReflectionSync::RegisterProgram(*prog, "temp://static_user.teasset");

    const TEClass *synced = reg.FindClass("StaticUser");
    TE_CHECK(synced != nullptr);
    if (synced)
    {
        const TEProperty *localCount = synced->FindProperty("LocalCount");
        TE_CHECK(localCount != nullptr && localCount->IsStatic() && localCount->IsPublic());
    }

    TScriptInterpreter interp;
    interp.LoadProgram(prog);
    interp.DispatchReady();

    TE_CHECK(Abs(interp.GetPropertyValue("g0").AsNumber() - 9.8) < 0.01);
    TE_CHECK(Abs(s_Gravity - 20.0f) < 0.01f);
    TE_CHECK(Abs(interp.GetPropertyValue("pk").AsNumber() - 42.0) < 0.01);
    TE_CHECK(Abs(s_PrivateKey - 1.0f) < 0.01f);
    TE_CHECK(Abs(s_ConstMax - 100.0f) < 0.01f);

    TScriptReflectionSync::UnregisterAsset("temp://static_user.teasset");
    reg.UnregisterClass("StaticTestPhysics");
}

TE_TEST_CASE(TScriptIDE, TScript_FunctionAttributeSpecifiersAndSyntaxErrors)
{
    TScriptDiagnostic diag;
    TScriptProgram prog;

    TEString validSrc = "class SpecActor\n"
                        "    public:\n"
                        "    #[Category = \"Combat|Actions\", DisplayName = \"Fire Weapon\", Tooltip = \"Fires on "
                        "server\", Server, Reliable]\n"
                        "    void ServerFire() {}\n"
                        "    #[MultiOut, Async, ServerOnly]\n"
                        "    void RunWave() {}\n";
    TE_CHECK(TScriptParser::ValidateSource(validSrc, &diag, &prog));
    TScriptReflectionSync::RegisterProgram(prog, "temp://spec_actor.teasset");

    const TEClass *cls = TEReflectionRegistry::Get().FindClass("SpecActor");
    TE_CHECK(cls != nullptr);
    if (cls)
    {
        const TEFunctionDesc *fire = cls->FindMethod("ServerFire");
        TE_CHECK(fire != nullptr);
        if (fire)
        {
            TE_CHECK_EQ(fire->Category, "Combat|Actions");
            TE_CHECK_EQ(fire->DisplayName, "Fire Weapon");
            TE_CHECK_EQ(fire->GetTooltip(), "Fires on server");
            TE_CHECK(fire->Net.IsServer() && fire->Net.IsReliable());
        }
        const TEFunctionDesc *wave = cls->FindMethod("RunWave");
        TE_CHECK(wave != nullptr && wave->IsMultiOut() && wave->IsAsync() && wave->IsServerOnly());
    }
    TScriptReflectionSync::UnregisterAsset("temp://spec_actor.teasset");

    // Syntax errors: access/static inside #[...], MultiOut+RPC, ServerOnly+Client
    TE_CHECK(!TScriptParser::ValidateSource("class E1\n #[Public]\n void F() {}\n", &diag));
    TE_CHECK(!TScriptParser::ValidateSource("class E2\n #[Static]\n void F() {}\n", &diag));
    TE_CHECK(!TScriptParser::ValidateSource("class E3\n #[MultiOut, Server]\n void F() {}\n", &diag));
    TE_CHECK(!TScriptParser::ValidateSource("class E4\n #[ServerOnly, Client]\n void F() {}\n", &diag));
}

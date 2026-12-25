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
    TEString badClassBody = "class TestComp : TComponent\n"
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
    TEString badStmt = "class TestComp : TComponent\n"
                       "    on_update(float dt) {\n"
                       "        asd\n"
                       "    }\n";
    auto diags2 = TScriptAutoComplete::ValidateTScript(badStmt);
    TE_CHECK(!diags2.IsEmpty());
    TE_CHECK_EQ(diags2[0].Line, 3);
    TE_CHECK(diags2[0].Column >= 1);
    TE_CHECK(!diags2[0].Suggestion.IsEmpty());

    // 3. Valid custom typed & untyped methods
    TEString validScript = "class TestComp : TComponent\n"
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

    TEString source = "class TestComp : TComponent\n"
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

    // ComponentRegistry type recognition in highlighter
    ComponentRegistry::Get().RegisterComponent<TransformComponent>("TransformComponent", "Transform");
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
    TEReflectionRegistry::Get().RegisterFunction(
        "StaticEngine.KeepMe", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });

    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().RegisterFunction(
        "DynamicPlugin.UnloadMe", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.KeepMe") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.UnloadMe") != nullptr);

    TEReflectionRegistry::Get().ClearPluginRegistrations();

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.KeepMe") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.UnloadMe") == nullptr);
}

TE_TEST_CASE(TScriptIDE, ReflectionRegistryConcurrentPluginOwnershipIsolation)
{
    TEReflectionRegistry::Get().RegisterFunction("StaticEngine.ConcurrentKeep",
                                                 [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                 { return TScriptValue(); });

    TEAtomic<bool> threadAEntered{false};
    TEAtomic<bool> threadBExited{false};

    TEThread threadA(
        [&]()
        {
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
            TE_CHECK(!TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());
        });

    TEThread threadB(
        [&]()
        {
            while (!threadAEntered.load())
            {
                TEYieldThread();
            }
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
            TEReflectionRegistry::Get().RegisterFunction("DynamicPlugin.ThreadB",
                                                         [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                         { return TScriptValue(); });
            TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
            threadBExited.store(true);
        });

    threadA.join();
    threadB.join();

    // Verify nested scopes on the same thread
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(true);
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
    TE_CHECK(TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());
    TEReflectionRegistry::Get().RegisterFunction(
        "DynamicPlugin.Nested", [](void *, TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue(); });
    TEReflectionRegistry::Get().SetRegistrationOwnerIsPlugin(false);
    TE_CHECK(!TEReflectionRegistry::Get().IsRegistrationOwnerPlugin());

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.ConcurrentKeep") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadA") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadB") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.Nested") != nullptr);

    TEReflectionRegistry::Get().ClearPluginRegistrations();

    TE_CHECK(TEReflectionRegistry::Get().FindFunction("StaticEngine.ConcurrentKeep") != nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadA") == nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.ThreadB") == nullptr);
    TE_CHECK(TEReflectionRegistry::Get().FindFunction("DynamicPlugin.Nested") == nullptr);
}

TE_TEST_CASE(TScriptIDE, ValidateSourceAndEditorTemplates)
{
    TEString gameManagerTemplate = "class GameRuleManager : TComponent\n\n"
                                   "    on_ready() {\n"
                                   "        TE_CORE_INFO(\"Game Manager initialized.\");\n"
                                   "    }\n";
    TScriptDiagnostic gmDiag;
    TScriptProgram gmProgram;
    TE_CHECK(TScriptParser::ValidateSource(gameManagerTemplate, &gmDiag, &gmProgram));
    TE_CHECK_EQ(gmProgram.classes.Num(), (size_t)1);

    TEString playerTemplate = "class PlayerController : TComponent\n\n"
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
    TEString scriptWithSections = "class SectionedComp : TComponent\n"
                                  "    public:\n"
                                  "    float speed = 5.0\n"
                                  "    private:\n"
                                  "    int internalState = 0\n"
                                  "    protected:\n"
                                  "    on_ready() {\n"
                                  "    }\n";
    TScriptDiagnostic diag;
    TE_CHECK(TScriptParser::ValidateSource(scriptWithSections, &diag));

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
    TE_CHECK(hasCompletion("pri", "private:"));
    TE_CHECK(hasCompletion("pro", "protected:"));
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
    nativeCls.AddProperty(TEProperty(
        "PublicHealth", "Float", offsetof(NativeTestActor, PublicHealth), sizeof(float),
        [](const void *inst) -> TEString
        { return TEString::FromFloat(static_cast<const NativeTestActor *>(inst)->PublicHealth); },
        [](void *inst, const TEString &s) -> bool
        {
            static_cast<NativeTestActor *>(inst)->PublicHealth = s.ToFloat();
            return true;
        },
        TEContainerKind::Single, "100.0", TEProp_EditAnywhere | TEProp_ScriptReadWrite | TEProp_Public));
    nativeCls.AddProperty(TEProperty(
        "ProtectedArmor", "Float", offsetof(NativeTestActor, ProtectedArmor), sizeof(float),
        [](const void *inst) -> TEString
        { return TEString::FromFloat(static_cast<const NativeTestActor *>(inst)->ProtectedArmor); },
        [](void *inst, const TEString &s) -> bool
        {
            static_cast<NativeTestActor *>(inst)->ProtectedArmor = s.ToFloat();
            return true;
        },
        TEContainerKind::Single, "25.0", TEProp_EditAnywhere | TEProp_ScriptReadWrite | TEProp_Protected));
    nativeCls.AddProperty(TEProperty(
        "PrivateSecret", "Float", offsetof(NativeTestActor, PrivateSecret), sizeof(float),
        [](const void *inst) -> TEString
        { return TEString::FromFloat(static_cast<const NativeTestActor *>(inst)->PrivateSecret); },
        [](void *inst, const TEString &s) -> bool
        {
            static_cast<NativeTestActor *>(inst)->PrivateSecret = s.ToFloat();
            return true;
        },
        TEContainerKind::Single, "999.0", TEProp_Private));

    TEFunctionDesc addScoreFn;
    addScoreFn.Name = "AddScore";
    addScoreFn.Flags = TEFunc_ScriptCallable | TEFunc_Public;
    addScoreFn.Thunk = [](void *inst, TESpan<const TScriptValue> args) -> TScriptValue
    {
        auto *actor = static_cast<NativeTestActor *>(inst);
        if (actor && args.size() >= 1)
            actor->Score += static_cast<float>(args[0].AsNumber());
        return TScriptValue::Number(actor ? static_cast<double>(actor->Score) : 0.0);
    };
    nativeCls.AddMethod(addScoreFn);

    TEFunctionDesc privateHelperFn;
    privateHelperFn.Name = "PrivateHelper";
    privateHelperFn.Flags = TEFunc_ScriptCallable | TEFunc_Private;
    privateHelperFn.Thunk = [](void *, TESpan<const TScriptValue>) -> TScriptValue
    { return TScriptValue::Number(777.0); };
    nativeCls.AddMethod(privateHelperFn);

    TEFunctionDesc staticDoubleFn;
    staticDoubleFn.Name = "StaticDouble";
    staticDoubleFn.Flags = TEFunc_ScriptCallable | TEFunc_Static | TEFunc_Public;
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
                         "        float p = self.PrivateHelper()\n"
                         "        float d = NativeTestActor.StaticDouble(21.0)\n"
                         "        float t = TestLib.Triple(7.0)\n"
                         "    }\n";

    TScriptProgram program;
    TScriptDiagnostic diag;
    TE_CHECK(TScriptParser::ValidateSource(scriptSrc, &diag, &program));
    TScriptReflectionSync::RegisterProgram(program, "temp://derived_actor.teasset");

    NativeTestActor nativeInst;
    TScriptInterpreter interp;
    interp.LoadProgram(program);
    interp.BindObject(&nativeInst, "NativeTestActor");

    TE_CHECK(interp.IsA("NativeTestActor"));

    interp.DispatchReady();

    TE_CHECK_EQ(nativeInst.PublicHealth, 80.0f);
    TE_CHECK_EQ(nativeInst.ProtectedArmor, 40.0f);
    // Private property write from subclass must be blocked
    TE_CHECK_EQ(nativeInst.PrivateSecret, 999.0f);
    TE_CHECK_EQ(nativeInst.Score, 12.0f);
    TE_CHECK_EQ(interp.GetPropertyValue("s").AsNumber(), 12.0);
    // Private method call from subclass must be blocked (returns Nil)
    TE_CHECK(interp.GetPropertyValue("p").IsNil());
    // Class-scoped static call & global TFunctionLibrary static call
    TE_CHECK_EQ(interp.GetPropertyValue("d").AsNumber(), 42.0);
    TE_CHECK_EQ(interp.GetPropertyValue("t").AsNumber(), 21.0);

    TScriptReflectionSync::UnregisterAsset("temp://derived_actor.teasset");
}

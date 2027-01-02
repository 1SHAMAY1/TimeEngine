#include "PreRequisites.h"
#include "PropertyDrawers.hpp"
#include "DataAsset.hpp"
#include "EditorUtils.hpp"
#include "Path2DComponent.hpp"
#include "SubSceneComponent.hpp"
#include "TilemapComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

struct TETestPluginCustomValue
{
    int32 Score = 0;
};

template <> struct TEPropertyDrawer<TETestPluginCustomValue>
{
    inline static int32 s_DrawCount = 0;
    inline static int32 s_LastSeenScore = -1;

    static bool Draw(void *addr, const TEString &displayName)
    {
        (void)displayName;
        if (!addr)
            return false;
        auto *val = TECast<TETestPluginCustomValue *>(addr);
        ++s_DrawCount;
        s_LastSeenScore = val->Score;
        val->Score += 5;
        return true;
    }

    static TEString Serialize(void *addr) { return TEString::FromInt(TECast<TETestPluginCustomValue *>(addr)->Score); }

    static void Deserialize(void *addr, const TEString &data)
    {
        TECast<TETestPluginCustomValue *>(addr)->Score = data.IsEmpty() ? 0 : data.ToInt();
    }
};

TE_NATIVE_TYPE(TETestPluginCustomValue)
TE_REGISTER_PROPERTY_DRAWER(TETestPluginCustomValue, &TEPropertyDrawer<TETestPluginCustomValue>::Draw)

TE_TEST_CASE(PropertyDrawers, BuiltinTiersRegistered)
{
    auto &refl = TEReflectionRegistry::Get();
    refl.RegisterPrimitives();
    auto &drawers = TEPropertyDrawerRegistry::Get();

    // Tier 1: ContainerDrawers
    TE_CHECK(drawers.HasContainerDrawer(TEContainerKind::Array));
    TE_CHECK(drawers.HasContainerDrawer(TEContainerKind::Map));
    TE_CHECK(drawers.HasContainerDrawer(TEContainerKind::Set));

    // Tier 2: Leaf scalars & compact overrides via decentralized TE_REGISTER_PROPERTY_DRAWER
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("bool")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("int32")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("float32")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("TEString")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("TEVector")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("TEColor")));
    TE_CHECK(drawers.HasTypeDrawer(refl.FindTypeId("TECurveFloat")));

    // Tier 3: Reflection KindDrawers
    TE_CHECK(drawers.HasKindDrawer(TETypeKind::Enum));
    TE_CHECK(drawers.HasKindDrawer(TETypeKind::Struct));
    TE_CHECK(drawers.HasKindDrawer(TETypeKind::Class));
    TE_CHECK(drawers.HasKindDrawer(TETypeKind::Asset));
}

TE_TEST_CASE(PropertyDrawers, ZeroEditCustomTypeNativeAndDataValueDispatch)
{
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TETestPluginCustomValue"));
    const TETypeId tid = TEReflectionRegistry::Get().FindTypeId("TETestPluginCustomValue");
    TE_CHECK(tid != TE_INVALID_TYPE_ID);
    TE_CHECK(TEPropertyDrawerRegistry::Get().HasTypeDrawer(tid));

    // 1) Native C++ pointer dispatch (Inspector / Settings / DualViewTrait)
    TEPropertyDrawer<TETestPluginCustomValue>::s_DrawCount = 0;
    TETestPluginCustomValue nativeVal;
    nativeVal.Score = 10;
    bool editedNative = TEPropertyDrawerRegistry::Get().DrawByTypeId(tid, &nativeVal, "CustomScore");
    TE_CHECK(editedNative);
    TE_CHECK_EQ(TEPropertyDrawer<TETestPluginCustomValue>::s_DrawCount, 1);
    TE_CHECK_EQ(TEPropertyDrawer<TETestPluginCustomValue>::s_LastSeenScore, 10);
    TE_CHECK_EQ(nativeVal.Score, 15);

    // 2) Dynamic DataPropertyValue dispatch (DataAsset / DataTable / UserStruct via EditorUtils)
    DataPropertyValue dpv = DataPropertyValue::CreateDefaultForType("TETestPluginCustomValue", TEContainerKind::Single);
    dpv.SetStringVal("42");
    TE_CHECK_EQ(dpv.GetTypeId(), tid);
    TE_CHECK(dpv.GetDataPtr() != nullptr);

    bool dirty = false;
    bool editedData = EditorUtils::DrawPropertyValueEditor("CustomScore", dpv, &dirty);
    TE_CHECK(editedData);
    TE_CHECK(dirty);
    TE_CHECK_EQ(TEPropertyDrawer<TETestPluginCustomValue>::s_DrawCount, 2);
    TE_CHECK_EQ(TEPropertyDrawer<TETestPluginCustomValue>::s_LastSeenScore, 42);
    TE_CHECK_EQ(dpv.GetStringVal(), TEString("47"));
}

TE_TEST_CASE(PropertyDrawers, DataPropertyValue_TypeIdAndDataPtr)
{
    DataPropertyValue intVal = DataPropertyValue::CreateDefaultForType("Int", TEContainerKind::Single);
    intVal.IntVal = 99;
    TE_CHECK(intVal.GetTypeId() != TE_INVALID_TYPE_ID);
    TE_CHECK_EQ(*TECast<int32 *>(intVal.GetDataPtr()), 99);

    DataPropertyValue mapVal = DataPropertyValue::CreateDefaultForType("Float", TEContainerKind::Map, "String");
    TE_CHECK(mapVal.GetTypeId() != TE_INVALID_TYPE_ID);
    TE_CHECK(mapVal.GetKeyTypeId() != TE_INVALID_TYPE_ID);
    TE_CHECK(mapVal.GetDataPtr() == mapVal.GetMapEntries());
}

TE_TEST_CASE(PropertyDrawers, ReflectedUIMetadataContextPropagation)
{
    TEProperty prop("Exposure", "float32");
    prop.SetClampRange(true, 0.25, true, 4.0);
    prop.SetSliderStyle(TEPropertySliderType::LabelLeft, TEPropertySliderThumb::Circle, true);

    TEPropertyDrawContext drawCtx = TEPropertyDrawContext::FromProperty(prop);
    TE_CHECK(drawCtx.HasClampMin && drawCtx.HasClampMax);
    TE_CHECK_EQ(drawCtx.ClampMin, 0.25);
    TE_CHECK_EQ(drawCtx.ClampMax, 4.0);
    TE_CHECK(drawCtx.SliderType == TEPropertySliderType::LabelLeft);
    TE_CHECK(drawCtx.SliderThumb == TEPropertySliderThumb::Circle);
    TE_CHECK(drawCtx.BoolStyle == TEPropertyBoolStyle::Toggle);

    TEProperty cbProp("InvertZoom", "bool");
    cbProp.SetBoolStyle(TEPropertyBoolStyle::Checkbox);
    TEPropertyDrawContext cbCtx = TEPropertyDrawContext::FromProperty(cbProp);
    TE_CHECK(cbCtx.BoolStyle == TEPropertyBoolStyle::Checkbox);

    TE_CHECK(TEPropertyDrawerRegistry::GetActiveDrawContext() == nullptr);
    {
        ScopedPropertyDrawContext outer(&drawCtx);
        TE_CHECK(TEPropertyDrawerRegistry::GetActiveDrawContext() == &drawCtx);
        {
            ScopedPropertyDrawContext inner(&cbCtx);
            TE_CHECK(TEPropertyDrawerRegistry::GetActiveDrawContext() == &cbCtx);
        }
        TE_CHECK(TEPropertyDrawerRegistry::GetActiveDrawContext() == &drawCtx);
    }
    TE_CHECK(TEPropertyDrawerRegistry::GetActiveDrawContext() == nullptr);

    // Verify TEHT-generated real reflected settings struct has live clamp/slider/checkbox metadata
    const TEStruct *camCfg = TEReflectionRegistry::Get().FindStruct("EditorViewportCameraConfig");
    TE_CHECK(camCfg != nullptr);
    if (camCfg)
    {
        const TEProperty *panSpeed = camCfg->FindProperty("CameraMoveSpeed");
        const TEProperty *invertZoom = camCfg->FindProperty("InvertZoomDirection");
        const TEProperty *smoothPan = camCfg->FindProperty("SmoothPan");
        TE_CHECK(panSpeed != nullptr && invertZoom != nullptr && smoothPan != nullptr);
        if (panSpeed)
        {
            TE_CHECK(panSpeed->HasClampMin() && panSpeed->HasClampMax());
            TE_CHECK_EQ(panSpeed->GetClampMin(), 0.5);
            TE_CHECK_EQ(panSpeed->GetClampMax(), 50.0);
            TE_CHECK(panSpeed->GetSliderType() == TEPropertySliderType::Overlay);
            TE_CHECK(panSpeed->GetSliderThumb() == TEPropertySliderThumb::Circle);
        }
        if (invertZoom)
            TE_CHECK(invertZoom->GetBoolStyle() == TEPropertyBoolStyle::Checkbox);
        if (smoothPan)
            TE_CHECK(smoothPan->GetBoolStyle() == TEPropertyBoolStyle::Toggle);
    }
}

namespace
{
struct TETestCallInEditorTarget
{
    int32 Counter = 0;

    void Increment() { ++Counter; }
    void AddAmount(int32 delta) { Counter += delta; }
    static void StaticPing() {}
};

struct TETestMetaActionComp
{
    int32 Value = 0;
};
} // namespace

TE_TEST_CASE(PropertyDrawers, CallInEditor_ExecFlagAndPreIndexedTable)
{
    // Verify CallInEditor occupies bit 3 of the packed 1-byte ExecFlags without growing TEFunctionNetConfig.
    TE_CHECK_EQ(static_cast<uint32>(TEFuncExec_CallInEditor), static_cast<uint32>(1u << 3));
    TE_CHECK_EQ(static_cast<uint32>(TEFunc_CallInEditor), static_cast<uint32>(1u << 11));
    TE_CHECK_EQ(sizeof(TEFunctionNetConfig), static_cast<size_t>(1));

    // Plain class without CallInEditor methods keeps m_EditorMethodIndices empty (zero heap allocs).
    TEClass plainCls("TETestPlainNoEditorBtns", "", sizeof(TETestCallInEditorTarget), nullptr);
    TEFunctionDesc normalMethod = MakeFunctionDesc("Increment", &TETestCallInEditorTarget::Increment);
    plainCls.AddMethod(TEMove(normalMethod));
    TE_CHECK(!plainCls.HasEditorMethods());
    TE_CHECK_EQ(plainCls.GetEditorMethodIndices().Num(), static_cast<size_t>(0));

    // Class with valid zero-arg CallInEditor + invalid static/parameterized entries only indexes the valid one.
    TEClass btnCls("TETestWithEditorBtns", "", sizeof(TETestCallInEditorTarget), nullptr);
    TEFunctionDesc validBtn = MakeFunctionDesc("Increment", &TETestCallInEditorTarget::Increment);
    validBtn.ExecFlags |= TEFuncExec_CallInEditor;
    validBtn.SyncFlagsFromSpec();
    TE_CHECK(validBtn.IsCallInEditor());
    TE_CHECK(validBtn.HasFlag(TEFunc_CallInEditor));

    TEFunctionDesc paramBtn = MakeFunctionDesc("AddAmount", &TETestCallInEditorTarget::AddAmount);
    paramBtn.ExecFlags |= TEFuncExec_CallInEditor;
    paramBtn.SyncFlagsFromSpec();

    TEFunctionDesc staticBtn = MakeFunctionDesc("StaticPing", &TETestCallInEditorTarget::StaticPing);
    staticBtn.Modifiers = TEMemberModifiers::Public(true);
    staticBtn.ExecFlags |= TEFuncExec_CallInEditor;
    staticBtn.SyncFlagsFromSpec();

    btnCls.AddMethod(TEMove(paramBtn));  // index 0 — rejected (has params)
    btnCls.AddMethod(TEMove(staticBtn)); // index 1 — rejected (static)
    btnCls.AddMethod(TEMove(validBtn));  // index 2 — accepted

    TE_CHECK(btnCls.HasEditorMethods());
    TE_CHECK_EQ(btnCls.GetEditorMethodIndices().Num(), static_cast<size_t>(1));
    TE_CHECK_EQ(btnCls.GetEditorMethodIndices()[0], static_cast<uint32>(2));

    TETestCallInEditorTarget target;
    target.Counter = 7;
    const TEFunctionDesc &indexed = btnCls.GetMethods()[btnCls.GetEditorMethodIndices()[0]];
    indexed.CallOn(&target, TESpan<const TScriptValue>{});
    TE_CHECK_EQ(target.Counter, 8);

    // Verify real TEHT-generated Path2DComponent::Clear and TilemapComponent::MarkCollidersDirty are pre-indexed.
    const TEClass *pathCls = TEReflectionRegistry::Get().FindClass("Path2DComponent");
    TE_CHECK(pathCls != nullptr);
    if (pathCls)
    {
        TE_CHECK(pathCls->HasEditorMethods());
        bool foundClear = false;
        for (size_t i = 0; i < pathCls->GetEditorMethodIndices().Num(); ++i)
        {
            const TEFunctionDesc &m = pathCls->GetMethods()[pathCls->GetEditorMethodIndices()[i]];
            if (m.Name == "Clear")
            {
                foundClear = true;
                TE_CHECK(m.IsCallInEditor());
                TE_CHECK_EQ(m.DisplayName, TEString("Clear Path"));
                Path2DComponent pc;
                pc.AddPoint(1.0f, 2.0f);
                pc.AddPoint(3.0f, 4.0f);
                TE_CHECK_EQ(pc.GetPointCount(), 2);
                m.CallOn(&pc, TESpan<const TScriptValue>{});
                TE_CHECK_EQ(pc.GetPointCount(), 0);
            }
        }
        TE_CHECK(foundClear);
    }

    const TEClass *tmCls = TEReflectionRegistry::Get().FindClass("TilemapComponent");
    TE_CHECK(tmCls != nullptr);
    if (tmCls)
    {
        TE_CHECK(tmCls->HasEditorMethods());
        bool foundMarkDirty = false;
        for (size_t i = 0; i < tmCls->GetEditorMethodIndices().Num(); ++i)
        {
            const TEFunctionDesc &m = tmCls->GetMethods()[tmCls->GetEditorMethodIndices()[i]];
            if (m.Name == "MarkCollidersDirty")
            {
                foundMarkDirty = true;
                TilemapComponent tm;
                tm.RebuildColliders(nullptr, NullEntity);
                TE_CHECK(!tm.AreCollidersDirty());
                m.CallOn(&tm, TESpan<const TScriptValue>{});
                TE_CHECK(tm.AreCollidersDirty());
            }
        }
        TE_CHECK(foundMarkDirty);
    }
}

TE_TEST_CASE(PropertyDrawers, ComponentMetadata_EditorActions_DispatchWithoutHardcoding)
{
    auto &compReg = ComponentRegistry::Get();

    // Verify SubSceneComponent registers its world-context actions via pure-data side table.
    const ComponentMetadata *subMeta = compReg.GetMetadata("SubSceneComponent");
    TE_CHECK(subMeta != nullptr);
    if (subMeta)
    {
        bool hasReload = false;
        bool hasClear = false;
        for (size_t i = 0; i < subMeta->EditorActions.Num(); ++i)
        {
            if (subMeta->EditorActions[i].Label == "Reload Sub-Scene")
                hasReload = true;
            if (subMeta->EditorActions[i].Label == "Clear Instance")
                hasClear = true;
        }
        TE_CHECK(hasReload);
        TE_CHECK(hasClear);
    }

    // Verify typed RegisterEditorAction and RegisterHiddenProperty dispatch cleanly.
    const TEString fakeCompName = "TETestMetaActionComp_UnitTest";
    EntityManager *seenEM = nullptr;
    EntityID seenID = 0;
    compReg.SetCurrentRegistrationPlugin("TestEditorActionsPlugin");
    compReg.RegisterCustomComponent(fakeCompName, fakeCompName, nullptr);
    compReg.RegisterHiddenProperty(fakeCompName, "InternalHandle");
    compReg.RegisterEditorAction<TETestMetaActionComp>(
        fakeCompName, "Bump Value",
        [&](EntityManager *em, EntityID id, TETestMetaActionComp *comp)
        {
            seenEM = em;
            seenID = id;
            comp->Value += 42;
        },
        "Actions", "Adds 42", false);
    compReg.SetCurrentRegistrationPlugin("");

    const ComponentMetadata *fakeMeta = compReg.GetMetadata(fakeCompName);
    TE_CHECK(fakeMeta != nullptr);
    if (fakeMeta)
    {
        TE_CHECK(fakeMeta->IsPropertyHidden("InternalHandle"));
        TE_CHECK(!fakeMeta->IsPropertyHidden("VisibleProp"));
        TE_CHECK_EQ(fakeMeta->EditorActions.Num(), static_cast<size_t>(1));
        TETestMetaActionComp inst;
        fakeMeta->EditorActions[0].Invoke(nullptr, 1234ULL, &inst);
        TE_CHECK(seenEM == nullptr);
        TE_CHECK_EQ(seenID, static_cast<EntityID>(1234ULL));
        TE_CHECK_EQ(inst.Value, 42);
        TE_CHECK(!fakeMeta->EditorActions[0].ModifiesScene);
    }

    compReg.UnregisterPlugin("TestEditorActionsPlugin");
    TE_CHECK(compReg.GetMetadata(fakeCompName) == nullptr);
}

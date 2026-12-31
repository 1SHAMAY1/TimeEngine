#include "PreRequisites.h"
#include "PropertyDrawers.hpp"
#include "DataAsset.hpp"
#include "EditorUtils.hpp"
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

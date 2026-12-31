#include "PreRequisites.h"
#include "UIAnchor.hpp"
#include "UIAsset.hpp"
#include "ViewModelAsset.hpp"
#include "EntityManager.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UISystems.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

static EntityID FindEntityByTag(EntityManager &em, const TEString &tag)
{
    EntityID found = 0;
    ComponentQuery<TagComponent> query(em);
    query.ForEach(
        [&](EntityID id, TagComponent &tc)
        {
            if (found == 0 && tc.Tag == tag)
                found = id;
        });
    return found;
}

TE_TEST_CASE(UMGWidgetSuite, UMG_AnchorAndLayoutMath)
{
    // Test TopLeft Anchor
    UICanvasSlot slotTopLeft;
    slotTopLeft.Anchors = UIAnchor::TopLeft();
    slotTopLeft.Offsets = UIMargin(10.0f, 20.0f, 100.0f, 50.0f);
    slotTopLeft.Alignment = TEVector2(0.0f, 0.0f);
    TEVector2 parentSize(800.0f, 600.0f);
    TEVector4 rectTL = slotTopLeft.ResolveRect(parentSize);
    TE_CHECK_EQ(rectTL.x, 10.0f);
    TE_CHECK_EQ(rectTL.y, 20.0f);
    TE_CHECK_EQ(rectTL.z, 100.0f);
    TE_CHECK_EQ(rectTL.w, 50.0f);

    // Test Center Anchor with 0.5 alignment
    UICanvasSlot slotCenter;
    slotCenter.Anchors = UIAnchor::Center();
    slotCenter.Offsets = UIMargin(0.0f, 0.0f, 200.0f, 100.0f);
    slotCenter.Alignment = TEVector2(0.5f, 0.5f);
    TEVector4 rectC = slotCenter.ResolveRect(parentSize);
    TE_CHECK_EQ(rectC.x, 300.0f);
    TE_CHECK_EQ(rectC.y, 250.0f);
    TE_CHECK_EQ(rectC.z, 200.0f);
    TE_CHECK_EQ(rectC.w, 100.0f);

    // Test StretchFull with 10px margins
    UICanvasSlot slotStretch;
    slotStretch.Anchors = UIAnchor::StretchFull();
    slotStretch.Offsets = UIMargin(10.0f, 10.0f, 10.0f, 10.0f);
    slotStretch.Alignment = TEVector2(0.0f, 0.0f);
    TEVector4 rectS = slotStretch.ResolveRect(parentSize);
    TE_CHECK_EQ(rectS.x, 10.0f);
    TE_CHECK_EQ(rectS.y, 10.0f);
    TE_CHECK_EQ(rectS.z, 780.0f);
    TE_CHECK_EQ(rectS.w, 580.0f);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_PureECSModalScreenStack)
{
    EntityManager em;
    const EntityID host = em.CreateEntity();
    auto *hostCanvas = em.AddComponent<HUDCanvasComponent>(host);
    TE_CHECK(hostCanvas != nullptr);

    const EntityID modal1 = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(modal1)->IsModal = true;
    em.AddComponent<HUDRectComponent>(modal1)->Visible = false;

    const EntityID modal2 = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(modal2)->IsModal = true;
    em.AddComponent<HUDRectComponent>(modal2)->Visible = false;

    UINavSystem::PushScreen(em, host, modal1);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 1u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), modal1);
    TE_CHECK(em.GetComponent<HUDRectComponent>(modal1)->Visible);

    UINavSystem::PushScreen(em, host, modal2);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 2u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), modal2);
    TE_CHECK(!em.GetComponent<HUDRectComponent>(modal1)->Visible);
    TE_CHECK(em.GetComponent<HUDRectComponent>(modal2)->Visible);

    // Pop top screen restores modal1
    TE_CHECK_EQ(UINavSystem::PopScreen(em, host), modal2);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 1u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), modal1);
    TE_CHECK(em.GetComponent<HUDRectComponent>(modal1)->Visible);
    TE_CHECK(!em.GetComponent<HUDRectComponent>(modal2)->Visible);

    TE_CHECK_EQ(UINavSystem::PopScreen(em, host), modal1);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 0u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), 0ull);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_DecentralizedNodeSpawnerRegistry)
{
    const char *builtIns[] = {"UIBorder", "UIImage", "UIText", "UIButton", "UIProgressBar", "UISlider", "UICanvasPanel"};
    for (const char *name : builtIns)
    {
        TE_CHECK(UIAssetNodeSpawnerRegistry::Has(name));
    }

    // Plugin-style custom UI node type registration with zero Engine hardcoding
    bool customInvoked = false;
    UIAssetNodeSpawnerRegistry::Register(
        "PluginCustomRadar",
        [&](EntityManager &em, uint64_t entity, const UIWidgetNodeDef &def)
        {
            customInvoked = true;
            auto *g = em.AddComponent<HUDGaugeComponent>(entity);
            g->Kind = EUIGaugeKind::RadialArc;
            g->Value = def.Value;
        });

    TE_CHECK(UIAssetNodeSpawnerRegistry::Has("PluginCustomRadar"));
    EntityManager em;
    UIAsset asset("CustomTest");
    UIWidgetNodeDef node;
    node.Type = "PluginCustomRadar";
    node.ID = "RadarNode";
    node.Value = 0.42f;
    node.ParentIndex = -1;
    asset.AddNode(node);

    const EntityID root = asset.SpawnIntoECS(em);
    TE_CHECK(root != 0);
    TE_CHECK(customInvoked);
    auto *gauge = em.GetComponent<HUDGaugeComponent>(root);
    TE_CHECK(gauge != nullptr);
    if (gauge)
    {
        TE_CHECK(gauge->Kind == EUIGaugeKind::RadialArc);
        TE_CHECK(Abs(gauge->Value - 0.42f) < 0.001f);
    }

    TE_CHECK(UIAssetNodeSpawnerRegistry::Unregister("PluginCustomRadar"));
    TE_CHECK(!UIAssetNodeSpawnerRegistry::Has("PluginCustomRadar"));
}

TE_TEST_CASE(UMGWidgetSuite, UMG_UIAssetPaddingAndCanvasSlotRoundTrip)
{
    TEString tmpPath = "Artifacts/Temp_Test_UIAsset_Slot.teasset";
    UIAsset asset("SlotTestUI");

    UIWidgetNodeDef root;
    root.Type = "UIBorder";
    root.ID = "Root";
    root.Size = TEVector2(420.0f, 300.0f);
    root.Padding = UIMargin(12.0f, 16.0f, 14.0f, 18.0f);
    root.ParentIndex = -1;
    asset.AddNode(root);

    UIWidgetNodeDef btn;
    btn.Type = "UIButton";
    btn.ID = "CenterBtn";
    btn.Text = "Play";
    btn.Size = TEVector2(150.0f, 40.0f);
    btn.ParentIndex = 0;
    btn.CanvasSlot.Anchors = UIAnchor::Center();
    btn.CanvasSlot.Offsets = UIMargin(5.0f, -10.0f, 150.0f, 40.0f);
    btn.CanvasSlot.Alignment = TEVector2(0.5f, 0.5f);
    btn.CanvasSlot.ZOrder = 7;
    btn.CanvasSlot.bAutoSize = true;
    asset.AddNode(btn);

    TE_CHECK(asset.SaveToFile(tmpPath));

    UIAsset loaded;
    TE_CHECK(loaded.LoadFromFile(tmpPath));
    TE_CHECK_EQ(loaded.GetNodes().Num(), 2u);

    const auto &lRoot = loaded.GetNodes()[0];
    TE_CHECK_EQ(lRoot.Padding.Left, 12.0f);
    TE_CHECK_EQ(lRoot.Padding.Top, 16.0f);
    TE_CHECK_EQ(lRoot.Padding.Right, 14.0f);
    TE_CHECK_EQ(lRoot.Padding.Bottom, 18.0f);

    const auto &lBtn = loaded.GetNodes()[1];
    TE_CHECK_EQ(lBtn.CanvasSlot.Anchors.Minimum.x, 0.5f);
    TE_CHECK_EQ(lBtn.CanvasSlot.Anchors.Maximum.y, 0.5f);
    TE_CHECK_EQ(lBtn.CanvasSlot.Offsets.Top, -10.0f);
    TE_CHECK_EQ(lBtn.CanvasSlot.Alignment.x, 0.5f);
    TE_CHECK_EQ(lBtn.CanvasSlot.ZOrder, 7);
    TE_CHECK(lBtn.CanvasSlot.bAutoSize);

    TEFileSystem::Remove(tmpPath);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_ComposableSubWidgetOverridesAndCycleGuard)
{
    TEString childPath = "Artifacts/Temp_Test_HealthBar.teasset";
    TEString parentPath = "Artifacts/Temp_Test_PlayerHUD.teasset";

    UIAsset healthBar("HealthBar");
    UIAssetVariableDef varDef;
    varDef.Name = "Label";
    varDef.Value = DataPropertyValue::FromString(EDataPropertyType::String, "CDO_Default", "String");
    healthBar.GetVariablesMutable().Add(varDef);

    UIWidgetNodeDef hbRoot;
    hbRoot.Type = "UIText";
    hbRoot.ID = "HealthLabel";
    hbRoot.ParentIndex = -1;
    UIBindingEntry b;
    b.TargetProperty = "Text";
    b.SourceField = "Label";
    hbRoot.Bindings.Add(b);
    healthBar.AddNode(hbRoot);
    TE_CHECK(healthBar.SaveToFile(childPath));

    UIAsset hud("PlayerHUD");
    UIWidgetNodeDef hudRoot;
    hudRoot.Type = "UIBorder";
    hudRoot.ID = "HUDRoot";
    hudRoot.ParentIndex = -1;
    hud.AddNode(hudRoot);

    UIWidgetNodeDef subNode;
    subNode.Type = "UISubWidget";
    subNode.ID = "PlayerHealth";
    subNode.ParentIndex = 0;
    subNode.SubWidgetAssetPath = childPath;
    UIAssetVariableDef ov;
    ov.Name = "Label";
    ov.Value = DataPropertyValue::FromString(EDataPropertyType::String, "Override_99", "String");
    subNode.InstanceOverrides.Add(ov);
    hud.AddNode(subNode);
    TE_CHECK(hud.SaveToFile(parentPath));

    EntityManager em;
    const EntityID rootEnt = hud.SpawnIntoECS(em);
    TE_CHECK(rootEnt != 0);

    const EntityID labelEnt = FindEntityByTag(em, "HealthLabel");
    TE_CHECK(labelEnt != 0);
    if (auto *txt = em.GetComponent<HUDTextComponent>(labelEnt))
        TE_CHECK_EQ(txt->Text, "Override_99");

    // Child CDO on disk must remain untouched
    UIAsset verifyCDO;
    TE_CHECK(verifyCDO.LoadFromFile(childPath));
    TE_CHECK_EQ(verifyCDO.GetVariables().Num(), 1u);
    TE_CHECK_EQ(verifyCDO.GetVariables()[0].Value.ToString(), "CDO_Default");

    // Cycle guard: self-referencing asset must terminate cleanly with placeholder entity
    TESet<TEString> visited;
    visited.Add(childPath);
    UIWidgetNodeDef cycleNode;
    cycleNode.Type = "UISubWidget";
    cycleNode.ID = "SelfCycle";
    cycleNode.ParentIndex = -1;
    cycleNode.SubWidgetAssetPath = childPath;
    UIAsset cyclic("Cyclic");
    cyclic.AddNode(cycleNode);
    const EntityID cycleEnt = cyclic.SpawnIntoECS(em, 0, 0, &visited);
    TE_CHECK(cycleEnt != 0);

    UIAsset::DespawnFromECS(em, rootEnt);
    TE_CHECK(!em.IsValid(rootEnt));
    TE_CHECK(!em.IsValid(labelEnt));

    TEFileSystem::Remove(childPath);
    TEFileSystem::Remove(parentPath);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_HUDDataStoreSoADirtyMaskAndVersionSkip)
{
    HUDDataStoreComponent store;
    store.StoreName = "Player";
    TE_CHECK(!store.IsDirty());
    TE_CHECK_EQ(store.Version, 0ull);

    store.SetFloat("Health", 100.0f);
    TE_CHECK(store.IsDirty());
    TE_CHECK_EQ(store.Version, 1ull);
    TE_CHECK(store.DirtyMask.TestBit(0));

    // Identical write must NOT bump Version or re-dirty slot
    store.ClearDirty();
    TE_CHECK(!store.IsDirty());
    store.SetFloat("Health", 100.0f);
    TE_CHECK(!store.IsDirty());
    TE_CHECK_EQ(store.Version, 1ull);

    // Mutating value bumps Version & sets exact slot bit
    store.SetFloat("Health", 60.0f);
    TE_CHECK(store.IsDirty());
    TE_CHECK_EQ(store.Version, 2ull);
    const HUDDataValue *val = store.GetValue("Health");
    TE_CHECK(val != nullptr);
    if (val)
        TE_CHECK(Abs(val->AsFloat() - 60.0f) < 0.001f);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_CachedReflectedECSBindingAndAllOps)
{
    EntityManager em;

    // Source entity with reflected HUDGaugeComponent (Value = 80.0f)
    const EntityID srcEnt = em.CreateEntity();
    auto *srcGauge = em.AddComponent<HUDGaugeComponent>(srcEnt);
    srcGauge->Value = 80.0f;

    // Target 1: HUDTextComponent bound directly via reflected offset to srcGauge->Value with FormatText
    const EntityID textEnt = em.CreateEntity();
    em.AddComponent<HUDTextComponent>(textEnt);
    auto *tBind = em.AddComponent<HUDBindingComponent>(textEnt);
    tBind->SourceEntity = srcEnt;
    tBind->SourceComponent = "HUDGaugeComponent";
    tBind->SourceField = "Value";
    tBind->TargetProperty = "Text";
    tBind->Op = EUIBindingOp::FormatText;
    tBind->FormatPattern = "{0} HP";

    // Target 2: HUDGaugeComponent bound via Normalize (/ 100.0f) + reflected generic target
    const EntityID barEnt = em.CreateEntity();
    em.AddComponent<HUDGaugeComponent>(barEnt);
    auto *bList = em.AddComponent<HUDBindingListComponent>(barEnt);

    HUDBindingComponent normBind;
    normBind.SourceEntity = srcEnt;
    normBind.SourceComponent = "HUDGaugeComponent";
    normBind.SourceField = "Value";
    normBind.TargetProperty = "Value";
    normBind.Op = EUIBindingOp::Normalize;
    normBind.ParamA = 100.0f;
    bList->Bindings.Add(normBind);

    HUDBindingComponent genericBind;
    genericBind.SourceEntity = srcEnt;
    genericBind.SourceComponent = "HUDGaugeComponent";
    genericBind.SourceField = "Value";
    genericBind.TargetProperty = "HUDGaugeComponent.Max";
    genericBind.Op = EUIBindingOp::ScaleOffset;
    genericBind.ParamA = 2.0f;
    genericBind.ParamB = 5.0f;
    bList->Bindings.Add(genericBind);

    // Fetch stable pointers after all archetype transitions have completed
    auto *txt = em.GetComponent<HUDTextComponent>(textEnt);
    auto *barGauge = em.GetComponent<HUDGaugeComponent>(barEnt);
    TE_CHECK(txt != nullptr);
    TE_CHECK(barGauge != nullptr);

    // First tick resolves cached offset once and updates targets
    UIBindingSystem::Update(em);
    tBind = em.GetComponent<HUDBindingComponent>(textEnt);
    bList = em.GetComponent<HUDBindingListComponent>(barEnt);
    TE_CHECK(bList != nullptr);
    TE_CHECK_EQ(bList->Bindings.Num(), 2u);
    TE_CHECK_EQ(static_cast<int>(bList->Bindings[0].CachedSourceKind),
                static_cast<int>(EHUDSourceKind::ReflectedComponent));
    TE_CHECK_EQ(static_cast<int>(bList->Bindings[0].CachedTargetKind), static_cast<int>(EHUDTargetKind::Value));
    TE_CHECK_EQ(static_cast<int>(bList->Bindings[1].CachedTargetKind),
                static_cast<int>(EHUDTargetKind::ReflectedGeneric));
    TE_CHECK(tBind->CachedSourceKind == EHUDSourceKind::ReflectedComponent);
    TE_CHECK(tBind->HasCachedValue);
    TE_CHECK(txt->Text.StartsWith("80"));
    TE_CHECK(txt->Text.EndsWith(" HP"));
    TE_CHECK_EQ(barGauge->Value, 0.8f);
    TE_CHECK_EQ(barGauge->Max, 165.0f);

    // Steady-state unchanged tick: modify target manually, verify unchanged hash skips overwrite (0-alloc fast path)
    txt->Text = "SentinelUnchanged";
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(txt->Text, "SentinelUnchanged");

    // Mutate reflected ECS field directly -> next tick propagates immediately via cached offset
    srcGauge = em.GetComponent<HUDGaugeComponent>(srcEnt);
    srcGauge->Value = 35.0f;
    UIBindingSystem::Update(em);
    TE_CHECK(txt->Text.StartsWith("35"));
    TE_CHECK(Abs(barGauge->Value - 0.35f) < 0.001f);
    TE_CHECK(Abs(barGauge->Max - 75.0f) < 0.001f);

    // Verify all EUIBindingOp conversions
    HUDBindingComponent opInv;
    opInv.Op = EUIBindingOp::InvertBool;
    TE_CHECK(!UIBindingSystem::ApplyBindingOp(opInv, HUDDataValue::FromBool(true)).AsBool());

    HUDBindingComponent opNeg;
    opNeg.Op = EUIBindingOp::Negate;
    TE_CHECK(Abs(UIBindingSystem::ApplyBindingOp(opNeg, HUDDataValue::FromFloat(12.0f)).AsFloat() + 12.0f) < 0.001f);

    HUDBindingComponent opScale;
    opScale.Op = EUIBindingOp::ScaleOffset;
    opScale.ParamA = 2.0f;
    opScale.ParamB = 5.0f;
    TE_CHECK(Abs(UIBindingSystem::ApplyBindingOp(opScale, HUDDataValue::FromFloat(10.0f)).AsFloat() - 25.0f) < 0.001f);

    HUDBindingComponent opClamp;
    opClamp.Op = EUIBindingOp::Clamp;
    opClamp.ParamA = 0.0f;
    opClamp.ParamB = 1.0f;
    TE_CHECK(Abs(UIBindingSystem::ApplyBindingOp(opClamp, HUDDataValue::FromFloat(3.5f)).AsFloat() - 1.0f) < 0.001f);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_NamedMultiDataStoresAndLayoutPush)
{
    EntityManager em;
    const EntityID storeEnt = em.CreateEntity();
    auto *playerStore = em.AddComponent<HUDDataStoreComponent>(storeEnt);
    playerStore->StoreName = "Player";
    playerStore->SetInt("Coins", 120);

    const EntityID coinsEnt = em.CreateEntity();
    em.AddComponent<HUDTextComponent>(coinsEnt);
    auto *bind = em.AddComponent<HUDBindingComponent>(coinsEnt);
    bind->SourceField = "Player.Coins";
    bind->TargetProperty = "Text";
    bind->Op = EUIBindingOp::FormatText;
    bind->FormatPattern = "{0}G";

    auto *txt = em.GetComponent<HUDTextComponent>(coinsEnt);
    TE_CHECK(txt != nullptr);

    UIBindingSystem::Update(em);
    TE_CHECK(bind->CachedSourceKind == EHUDSourceKind::DataStore);
    TE_CHECK_EQ(txt->Text, "120G");

    playerStore->SetInt("Coins", 250);
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(txt->Text, "250G");

    // Dirty push to TimeHUDLayout
    TimeHUDLayout layout;
    UIBindingSystem::PushDataStoreToLayout(*playerStore, layout, true);
    playerStore->ClearDirty();
    TE_CHECK(!playerStore->IsDirty());
}

TE_TEST_CASE(UMGWidgetSuite, UMG_ViewModelAssetDataStoreAndZeroOverhead)
{
    const TEString vmPath = "TempTest_PlayerVM.teasset";
    ViewModelAsset vmAsset("PlayerVM");
    ViewModelFieldDef f;
    f.Name = "Gold";
    f.Value.Type = EDataPropertyType::Float;
    f.Value.FloatVal = 42.0f;
    vmAsset.AddField(f);
    TE_CHECK(vmAsset.SaveToFile(vmPath));

    HUDDataStoreComponent store;
    TE_CHECK(ViewModelAsset::LoadIntoDataStore(vmPath, store));
    TE_CHECK_EQ(store.StoreName, "PlayerVM");
    const HUDDataValue *gold = store.GetValue("Gold");
    TE_CHECK(gold != nullptr);
    if (gold)
        TE_CHECK(Abs(gold->AsFloat() - 42.0f) < 0.001f);
    TEFileSystem::Remove(vmPath);

    // Zero-overhead check: static UIAsset with 0 vars and 0 attached ViewModels attaches NO HUDDataStoreComponent
    EntityManager em;
    UIAsset emptyUI("StaticCard");
    UIWidgetNodeDef r;
    r.Type = "UIBorder";
    r.ID = "CardRoot";
    r.ParentIndex = -1;
    emptyUI.AddNode(r);
    const EntityID staticRoot = emptyUI.SpawnIntoECS(em);
    TE_CHECK(staticRoot != 0);
    TE_CHECK(!em.HasComponent<HUDDataStoreComponent>(staticRoot));

    // Verify pure-ECS HUD components are registered in TEReflectionRegistry
    auto &refl = TEReflectionRegistry::Get();
    TE_CHECK(refl.FindClass("HUDCanvasComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDRectComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDTextComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDGaugeComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDButtonComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDDataStoreComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDBindingComponent") != nullptr);
}

TE_TEST_CASE(UMGWidgetSuite, ViewModelAsset_PropertySpecRoundTrip)
{
    const TEString vmPath = "TempTest_SpecVM.teasset";
    ViewModelAsset vm("SpecVM");

    ViewModelFieldDef f0;
    f0.Name = "Score";
    f0.Value.Type = EDataPropertyType::Int;
    f0.Value.IntVal = 10;
    TE_CHECK(f0.RareSpec == nullptr);
    vm.AddField(f0);

    ViewModelFieldDef f1;
    f1.Name = "Armor";
    f1.Value.Type = EDataPropertyType::Float;
    f1.Value.FloatVal = 50.0f;
    auto &sp = f1.EnsureSpec();
    sp.Category = "HUD|Stats";
    sp.Tooltip = "Displayed armor value";
    sp.Editability = TEPropertyEditability::ReadOnly;
    vm.AddField(f1);

    TE_CHECK(vm.SaveToFile(vmPath));

    ViewModelAsset loaded;
    TE_CHECK(loaded.LoadFromFile(vmPath));
    TE_CHECK_EQ(loaded.GetFields().Num(), static_cast<size_t>(2));
    TE_CHECK(loaded.GetFields()[0].RareSpec == nullptr);
    TE_CHECK(loaded.GetFields()[1].RareSpec != nullptr);
    if (loaded.GetFields()[1].RareSpec)
    {
        TE_CHECK_EQ(loaded.GetFields()[1].RareSpec->Category, "HUD|Stats");
        TE_CHECK_EQ(loaded.GetFields()[1].RareSpec->Tooltip, "Displayed armor value");
        TE_CHECK(loaded.GetFields()[1].RareSpec->Editability == TEPropertyEditability::ReadOnly);
    }
    TEFileSystem::Remove(vmPath);
}

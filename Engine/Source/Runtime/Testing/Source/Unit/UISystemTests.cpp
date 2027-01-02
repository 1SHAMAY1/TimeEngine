#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "Events/KeyEvent.h"
#include "InputRouting.hpp"
#include "Reflection/TEReflection.hpp"
#include "TagComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UIMaterialRenderer.hpp"
#include "UI/UISystems.hpp"
#include "UIAnchor.hpp"
#include "UIAsset.hpp"
#include "UIWidgetComponent.hpp"
#include "Utils/TEFileSystem.hpp"
#include "ViewModelAsset.hpp"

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

TE_TEST_CASE(UISystemSuite, UI_AnchorAndLayoutMath)
{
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

    UICanvasSlot slotCenter;
    slotCenter.Anchors = UIAnchor::Center();
    slotCenter.Offsets = UIMargin(0.0f, 0.0f, 200.0f, 100.0f);
    slotCenter.Alignment = TEVector2(0.5f, 0.5f);
    TEVector4 rectC = slotCenter.ResolveRect(parentSize);
    TE_CHECK_EQ(rectC.x, 300.0f);
    TE_CHECK_EQ(rectC.y, 250.0f);
    TE_CHECK_EQ(rectC.z, 200.0f);
    TE_CHECK_EQ(rectC.w, 100.0f);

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

TE_TEST_CASE(UISystemSuite, UINav_ScreenStackInputConfig)
{
    EntityManager em;
    const EntityID host = em.CreateEntity();
    auto *hostCanvas = em.AddComponent<HUDCanvasComponent>(host);
    TE_CHECK(hostCanvas != nullptr);
    hostCanvas->InputConfig = UIInputConfig::MakeGameOnly(ECursorLockMode::Locked, false);

    const EntityID modal1 = em.CreateEntity();
    auto *m1Canvas = em.AddComponent<HUDCanvasComponent>(modal1);
    m1Canvas->IsModal = true;
    m1Canvas->InputConfig = UIInputConfig::MakeUIOnly(true);
    em.AddComponent<HUDRectComponent>(modal1)->Visible = false;

    const EntityID modal2 = em.CreateEntity();
    auto *m2Canvas = em.AddComponent<HUDCanvasComponent>(modal2);
    m2Canvas->IsModal = true;
    m2Canvas->InputConfig = UIInputConfig::MakeGameAndUI(true, false, false);
    em.AddComponent<HUDRectComponent>(modal2)->Visible = false;

    UINavSystem::PushScreen(em, host, modal1);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 1u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), modal1);
    TE_CHECK(em.GetComponent<HUDRectComponent>(modal1)->Visible);
    TE_CHECK(InputRouting::GetEffectivePolicy().ShowCursor);
    TE_CHECK(InputRouting::GetEffectivePolicy().IgnoreMoveInput);
    TE_CHECK(!InputRouting::GetEffectivePolicy().AllowGameplayKeyboard);

    UINavSystem::PushScreen(em, host, modal2);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 2u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, host), modal2);
    TE_CHECK(!em.GetComponent<HUDRectComponent>(modal1)->Visible);
    TE_CHECK(em.GetComponent<HUDRectComponent>(modal2)->Visible);
    TE_CHECK(!InputRouting::GetEffectivePolicy().IgnoreMoveInput);

    // Pop modal2 restores modal1 (UIOnly)
    TE_CHECK_EQ(UINavSystem::PopScreen(em, host), modal2);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 1u);
    TE_CHECK(InputRouting::GetEffectivePolicy().IgnoreMoveInput);

    // Pop modal1 restores host (GameOnly)
    TE_CHECK_EQ(UINavSystem::PopScreen(em, host), modal1);
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, host), 0u);
    TE_CHECK(!InputRouting::GetEffectivePolicy().ShowCursor);
    TE_CHECK(InputRouting::GetEffectivePolicy().CursorLockMode == ECursorLockMode::Locked);
    TE_CHECK(InputRouting::GetEffectivePolicy().AllowGameplayKeyboard);
}

TE_TEST_CASE(UISystemSuite, UIAsset_PureECSRoundTrip)
{
    TEString tmpPath = "Artifacts/Temp_Test_PureECS_UIAsset.teasset";
    UIAsset asset("PureECSRoundTrip");
    asset.m_DesignResolution = TEVector2(1600.0f, 900.0f);
    asset.m_DPIScaleRule = EUIDPIScaleRule::Vertical;
    asset.SetInputConfig(UIInputConfig::MakeUIOnly(true));
    asset.SetTScriptSource("on_ready() {\n    counter = 1;\n}\n");

    UIBindingEntry b;
    b.TargetProperty = "Text";
    b.SourceField = "Player.HP";
    b.Op = EUIBindingOp::FormatText;
    b.FormatParam = "{0} HP";
    asset.AddBinding(b);

    asset.EnsureDefaultComponents();
    auto &container = asset.GetComponentContainer();
    EntityManager *em = container.GetEntityManager();
    const EntityID rootId = container.GetRootID();

    const EntityID panelId = container.CreateChildNode("Panel", rootId);
    auto *prc = em->AddComponent<HUDRectComponent>(panelId);
    prc->Size = TEVector2(420.0f, 260.0f);
    prc->ClipChildren = true;
    auto *pimg = em->AddComponent<HUDImageComponent>(panelId);
    pimg->DrawAs = EUIBrushDrawAs::Border9Slice;
    pimg->MaterialPath = "Materials/UI/MAT_UI_FrostedGlass.teasset";
    pimg->BorderWidth = 2.0f;
    auto *grp = em->AddComponent<HUDLayoutGroupComponent>(panelId);
    grp->Mode = EUILayoutMode::Vertical;
    grp->Spacing = 10.0f;

    const EntityID btnId = container.CreateChildNode("ToggleBtn", panelId);
    em->AddComponent<HUDRectComponent>(btnId)->Size = TEVector2(180.0f, 40.0f);
    auto *btn = em->AddComponent<HUDButtonComponent>(btnId);
    btn->Label = "Audio";
    btn->ToggleMode = true;
    btn->Checked = true;
    btn->NormalSkinPath = "Textures/UI/Buttons/TEX_Btn_Dark_Normal.png";
    btn->SkinSliceBordersPx = TEVector4(10.0f, 10.0f, 10.0f, 10.0f);
    btn->FontSize = 16.0f;

    // Container operations: Duplicate, Move, Reparent cycle guard
    const EntityID dupId = container.DuplicateNode(btnId);
    TE_CHECK(dupId != 0 && dupId != btnId);
    TE_CHECK(!container.ReparentNode(panelId, btnId)); // cycle must be rejected
    TE_CHECK(container.DeleteNode(dupId));

    TE_CHECK(asset.SaveToFile(tmpPath));

    UIAsset loaded;
    TE_CHECK(loaded.LoadFromFile(tmpPath));
    TE_CHECK_EQ(loaded.GetName(), "PureECSRoundTrip");
    TE_CHECK_EQ(loaded.m_DesignResolution.x, 1600.0f);
    TE_CHECK_EQ(loaded.m_DesignResolution.y, 900.0f);
    TE_CHECK(loaded.m_DPIScaleRule == EUIDPIScaleRule::Vertical);
    TE_CHECK(loaded.GetInputConfig().InputMode == EUIInputMode::UIOnly);
    TE_CHECK(loaded.GetTScriptSource().Find("counter = 1") >= 0);
    TE_CHECK_EQ(loaded.GetBindings().Num(), 1u);
    TE_CHECK_EQ(loaded.GetBindings()[0].FormatParam, "{0} HP");

    EntityManager spawnEm;
    const EntityID spawnedRoot = loaded.SpawnIntoECS(spawnEm);
    TE_CHECK(spawnedRoot != 0);
    const EntityID spawnedPanel = FindEntityByTag(spawnEm, "Panel");
    const EntityID spawnedBtn = FindEntityByTag(spawnEm, "ToggleBtn");
    TE_CHECK(spawnedPanel != 0);
    TE_CHECK(spawnedBtn != 0);
    if (spawnedPanel != 0 && spawnedBtn != 0)
    {
        auto *btc = spawnEm.GetComponent<TransformComponent>(spawnedBtn);
        auto *prc2 = spawnEm.GetComponent<HUDRectComponent>(spawnedPanel);
        auto *pimg2 = spawnEm.GetComponent<HUDImageComponent>(spawnedPanel);
        auto *pgrp2 = spawnEm.GetComponent<HUDLayoutGroupComponent>(spawnedPanel);
        auto *btn2 = spawnEm.GetComponent<HUDButtonComponent>(spawnedBtn);
        TE_CHECK(btc != nullptr && btc->Parent == spawnedPanel);
        TE_CHECK(prc2 != nullptr && prc2->ClipChildren);
        TE_CHECK(pimg2 != nullptr && pimg2->DrawAs == EUIBrushDrawAs::Border9Slice);
        if (pimg2)
            TE_CHECK_EQ(pimg2->MaterialPath, "Materials/UI/MAT_UI_FrostedGlass.teasset");
        TE_CHECK(pgrp2 != nullptr && pgrp2->Mode == EUILayoutMode::Vertical);
        TE_CHECK(btn2 != nullptr && btn2->ToggleMode && btn2->Checked);
        if (btn2)
            TE_CHECK_EQ(btn2->SkinSliceBordersPx.x, 10.0f);
    }
    TE_CHECK(spawnEm.HasComponent<HUDScriptComponent>(spawnedRoot));

    UIAsset::DespawnFromECS(spawnEm, spawnedRoot);
    TEFileSystem::Remove(tmpPath);
}

TE_TEST_CASE(UISystemSuite, UIAsset_HUDSubWidgetOverridesAndCycleGuard)
{
    TEString childPath = "Artifacts/Temp_Test_HealthBar.teasset";
    TEString parentPath = "Artifacts/Temp_Test_PlayerHUD.teasset";

    UIAsset healthBar("HealthBar");
    UIAssetVariableDef varDef;
    varDef.Name = "Label";
    varDef.Value = DataPropertyValue::FromString(EDataPropertyType::String, "CDO_Default", "String");
    healthBar.GetVariablesMutable().Add(varDef);
    healthBar.EnsureDefaultComponents();
    auto &childC = healthBar.GetComponentContainer();
    auto *childEm = childC.GetEntityManager();
    const EntityID lblId = childC.CreateChildNode("HealthLabel", childC.GetRootID());
    childEm->AddComponent<HUDRectComponent>(lblId)->Size = TEVector2(180.0f, 24.0f);
    childEm->AddComponent<HUDTextComponent>(lblId);
    auto *lblBind = childEm->AddComponent<HUDBindingComponent>(lblId);
    lblBind->TargetProperty = "Text";
    lblBind->SourceField = "Label";
    TE_CHECK(healthBar.SaveToFile(childPath));

    UIAsset hud("PlayerHUD");
    hud.EnsureDefaultComponents();
    auto &parentC = hud.GetComponentContainer();
    auto *parentEm = parentC.GetEntityManager();
    const EntityID subId = parentC.CreateChildNode("PlayerHealth", parentC.GetRootID());
    parentEm->AddComponent<HUDRectComponent>(subId)->Size = TEVector2(200.0f, 32.0f);
    auto *subComp = parentEm->AddComponent<HUDSubWidgetComponent>(subId);
    subComp->SubWidgetAssetPath = childPath;
    subComp->SetOverride("Label", "Override_99");
    TE_CHECK(hud.SaveToFile(parentPath));

    EntityManager em;
    const EntityID rootEnt = hud.SpawnIntoECS(em);
    TE_CHECK(rootEnt != 0);

    const EntityID spawnedLabel = FindEntityByTag(em, "HealthLabel");
    TE_CHECK(spawnedLabel != 0);
    if (auto *txt = em.GetComponent<HUDTextComponent>(spawnedLabel))
        TE_CHECK_EQ(txt->Text, "Override_99");

    // Child CDO on disk remains untouched
    UIAsset verifyCDO;
    TE_CHECK(verifyCDO.LoadFromFile(childPath));
    TE_CHECK_EQ(verifyCDO.GetVariables().Num(), 1u);
    TE_CHECK_EQ(verifyCDO.GetVariables()[0].Value.ToString(), "CDO_Default");

    // Cycle guard terminates cleanly
    TESet<TEString> visited;
    visited.Add(childPath);
    UIAsset cyclic("Cyclic");
    cyclic.EnsureDefaultComponents();
    auto *cycSub = cyclic.GetComponentContainer().GetEntityManager()->AddComponent<HUDSubWidgetComponent>(
        cyclic.GetComponentContainer().GetRootID());
    cycSub->SubWidgetAssetPath = childPath;
    const EntityID cycRoot = cyclic.SpawnIntoECS(em, 0, 0, &visited);
    TE_CHECK(cycRoot != 0);

    UIAsset::DespawnFromECS(em, rootEnt);
    TE_CHECK(!em.IsValid(rootEnt));
    TE_CHECK(!em.IsValid(spawnedLabel));

    TEFileSystem::Remove(childPath);
    TEFileSystem::Remove(parentPath);
}

TE_TEST_CASE(UISystemSuite, UIAsset_TScriptAndViewModelCoexistence)
{
    EntityManager em;
    const EntityID root = em.CreateEntity();
    em.AddComponent<TransformComponent>(root);
    auto *store = em.AddComponent<HUDDataStoreComponent>(root);
    store->StoreName = "HUD";
    store->SetInt("Score", 10);

    auto *sc = em.AddComponent<HUDScriptComponent>(root);
    sc->ScriptSource = "on_ready() {\n"
                       "    Score = Score + 5;\n"
                       "}\n"
                       "on_button_click(action) {\n"
                       "    if (action == \"gain\") {\n"
                       "        Score = Score + 25;\n"
                       "    }\n"
                       "}\n";

    const EntityID labelEnt = em.CreateEntity();
    em.AddComponent<TransformComponent>(labelEnt)->Parent = root;
    em.AddComponent<HUDTextComponent>(labelEnt);
    auto *bind = em.AddComponent<HUDBindingComponent>(labelEnt);
    bind->SourceField = "HUD.Score";
    bind->TargetProperty = "Text";
    bind->Op = EUIBindingOp::FormatText;
    bind->FormatPattern = "Score: {0}";

    HUDScriptSystem::Tick(em, 0.016f, nullptr);
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(em.GetComponent<HUDTextComponent>(labelEnt)->Text, "Score: 15");

    HUDScriptSystem::DispatchButtonClick(em, labelEnt, "gain");
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(em.GetComponent<HUDTextComponent>(labelEnt)->Text, "Score: 40");

    HUDScriptSystem::ResetEntity(static_cast<uint64_t>(root));
}

TE_TEST_CASE(UISystemSuite, UILayout_TopologicalDepthMultiCanvasAndGroups)
{
    EntityManager em;

    // Intentionally create CHILD before PARENT to guarantee depth-sorted frame-1 resolution
    const EntityID child = em.CreateEntity();
    em.AddComponent<TransformComponent>(child);
    em.AddComponent<HUDRectComponent>(child);
    em.GetComponent<HUDRectComponent>(child)->Offset = TEVector2(10.0f, 10.0f);
    em.GetComponent<HUDRectComponent>(child)->Size = TEVector2(100.0f, 40.0f);

    const EntityID parent = em.CreateEntity();
    em.AddComponent<TransformComponent>(parent);
    em.AddComponent<HUDCanvasComponent>(parent);
    em.AddComponent<HUDRectComponent>(parent);
    auto *parentCanvas = em.GetComponent<HUDCanvasComponent>(parent);
    parentCanvas->ReferenceSize = TEVector2(1000.0f, 500.0f);
    parentCanvas->ScaleMode = EUIScaleMode::ScaleWithViewport;
    parentCanvas->ScaleRule = EUIDPIScaleRule::Vertical;
    em.GetComponent<HUDRectComponent>(parent)->Offset = TEVector2(50.0f, 50.0f);
    em.GetComponent<HUDRectComponent>(parent)->Size = TEVector2(300.0f, 200.0f);
    em.GetComponent<TransformComponent>(child)->Parent = parent;

    // Independent second canvas (PixelPerfect scale = 1.0x)
    const EntityID canvas2 = em.CreateEntity();
    em.AddComponent<TransformComponent>(canvas2);
    em.AddComponent<HUDCanvasComponent>(canvas2);
    em.AddComponent<HUDRectComponent>(canvas2);
    em.GetComponent<HUDCanvasComponent>(canvas2)->ScaleMode = EUIScaleMode::PixelPerfect;
    em.GetComponent<HUDRectComponent>(canvas2)->Size = TEVector2(120.0f, 60.0f);

    // Horizontal layout group container
    const EntityID hbox = em.CreateEntity();
    em.AddComponent<TransformComponent>(hbox);
    em.AddComponent<HUDRectComponent>(hbox);
    em.AddComponent<HUDLayoutGroupComponent>(hbox);
    em.GetComponent<HUDRectComponent>(hbox)->Offset = TEVector2(0.0f, 0.0f);
    em.GetComponent<HUDRectComponent>(hbox)->Size = TEVector2(400.0f, 80.0f);
    auto *hGrp = em.GetComponent<HUDLayoutGroupComponent>(hbox);
    hGrp->Mode = EUILayoutMode::Horizontal;
    hGrp->Spacing = 10.0f;
    hGrp->ContentPadding = TEVector4(5.0f, 5.0f, 5.0f, 5.0f);

    const EntityID hb1 = em.CreateEntity();
    em.AddComponent<TransformComponent>(hb1);
    em.AddComponent<HUDRectComponent>(hb1);
    em.GetComponent<TransformComponent>(hb1)->Parent = hbox;
    em.GetComponent<HUDRectComponent>(hb1)->Size = TEVector2(50.0f, 30.0f);
    em.GetComponent<HUDRectComponent>(hb1)->ZOrder = 1;

    const EntityID hb2 = em.CreateEntity();
    em.AddComponent<TransformComponent>(hb2);
    em.AddComponent<HUDRectComponent>(hb2);
    em.GetComponent<TransformComponent>(hb2)->Parent = hbox;
    em.GetComponent<HUDRectComponent>(hb2)->Size = TEVector2(70.0f, 30.0f);
    em.GetComponent<HUDRectComponent>(hb2)->ZOrder = 2;

    // Viewport height = 1000 -> canvas1 scale = 2.0x, canvas2 scale = 1.0x
    UILayoutSystem::Update(em, UIRect{0.0f, 0.0f, 2000.0f, 1000.0f});

    auto *parentRC = em.GetComponent<HUDRectComponent>(parent);
    auto *childRC = em.GetComponent<HUDRectComponent>(child);
    auto *c2RC = em.GetComponent<HUDRectComponent>(canvas2);
    TE_CHECK(Abs(parentRC->ScreenRect.X - 100.0f) < 0.01f);
    TE_CHECK(Abs(childRC->ScreenRect.X - 120.0f) < 0.01f);
    TE_CHECK(Abs(childRC->ScreenRect.W - 200.0f) < 0.01f);
    TE_CHECK(Abs(c2RC->ScreenRect.W - 120.0f) < 0.01f); // independent PixelPerfect canvas
    TE_CHECK(Abs(em.GetComponent<HUDRectComponent>(hb1)->ScreenRect.X - 5.0f) < 0.01f);
    TE_CHECK(Abs(em.GetComponent<HUDRectComponent>(hb2)->ScreenRect.X - 65.0f) < 0.01f);
}

TE_TEST_CASE(UISystemSuite, TimeHUD_DataStoreSoADirtyMaskAndVersionSkip)
{
    HUDDataStoreComponent store;
    store.StoreName = "Player";
    TE_CHECK(!store.IsDirty());
    TE_CHECK_EQ(store.Version, 0ull);

    store.SetFloat("Health", 100.0f);
    TE_CHECK(store.IsDirty());
    TE_CHECK_EQ(store.Version, 1ull);
    TE_CHECK(store.DirtyMask.TestBit(0));

    store.ClearDirty();
    TE_CHECK(!store.IsDirty());
    store.SetFloat("Health", 100.0f);
    TE_CHECK(!store.IsDirty());
    TE_CHECK_EQ(store.Version, 1ull);

    store.SetFloat("Health", 60.0f);
    TE_CHECK(store.IsDirty());
    TE_CHECK_EQ(store.Version, 2ull);
    const HUDDataValue *val = store.GetValue("Health");
    TE_CHECK(val != nullptr);
    if (val)
        TE_CHECK(Abs(val->AsFloat() - 60.0f) < 0.001f);
}

TE_TEST_CASE(UISystemSuite, UI_CachedReflectedECSBindingAndAllOps)
{
    EntityManager em;
    const EntityID srcEnt = em.CreateEntity();
    auto *srcGauge = em.AddComponent<HUDGaugeComponent>(srcEnt);
    srcGauge->Value = 80.0f;

    const EntityID textEnt = em.CreateEntity();
    em.AddComponent<HUDTextComponent>(textEnt);
    auto *tBind = em.AddComponent<HUDBindingComponent>(textEnt);
    tBind->SourceEntity = srcEnt;
    tBind->SourceComponent = "HUDGaugeComponent";
    tBind->SourceField = "Value";
    tBind->TargetProperty = "Text";
    tBind->Op = EUIBindingOp::FormatText;
    tBind->FormatPattern = "{0} HP";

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

    auto *txt = em.GetComponent<HUDTextComponent>(textEnt);
    auto *barGauge = em.GetComponent<HUDGaugeComponent>(barEnt);
    UIBindingSystem::Update(em);
    TE_CHECK(txt->Text.StartsWith("80"));
    TE_CHECK(txt->Text.EndsWith(" HP"));
    TE_CHECK_EQ(barGauge->Value, 0.8f);
    TE_CHECK_EQ(barGauge->Max, 165.0f);

    txt->Text = "SentinelUnchanged";
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(txt->Text, "SentinelUnchanged");

    srcGauge = em.GetComponent<HUDGaugeComponent>(srcEnt);
    srcGauge->Value = 35.0f;
    UIBindingSystem::Update(em);
    TE_CHECK(txt->Text.StartsWith("35"));
    TE_CHECK(Abs(barGauge->Value - 0.35f) < 0.001f);
    TE_CHECK(Abs(barGauge->Max - 75.0f) < 0.001f);
}

TE_TEST_CASE(UISystemSuite, UI_NamedMultiDataStoresAndLayoutPush)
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
    UIBindingSystem::Update(em);
    TE_CHECK(bind->CachedSourceKind == EHUDSourceKind::DataStore);
    TE_CHECK_EQ(txt->Text, "120G");

    playerStore->SetInt("Coins", 250);
    UIBindingSystem::Update(em);
    TE_CHECK_EQ(txt->Text, "250G");

    TimeHUDLayout layout;
    UIBindingSystem::PushDataStoreToLayout(*playerStore, layout, true);
    playerStore->ClearDirty();
    TE_CHECK(!playerStore->IsDirty());
}

TE_TEST_CASE(UISystemSuite, UI_ViewModelAssetDataStoreAndZeroOverhead)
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

    // Zero-overhead check: static pure-ECS UIAsset attaches NO HUDDataStoreComponent and NO HUDScriptComponent
    EntityManager em;
    UIAsset emptyUI("StaticCard");
    emptyUI.EnsureDefaultComponents();
    const EntityID staticRoot = emptyUI.SpawnIntoECS(em);
    TE_CHECK(staticRoot != 0);
    TE_CHECK(!em.HasComponent<HUDDataStoreComponent>(staticRoot));
    TE_CHECK(!em.HasComponent<HUDScriptComponent>(staticRoot));

    auto &refl = TEReflectionRegistry::Get();
    TE_CHECK(refl.FindClass("HUDCanvasComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDRectComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDLayoutGroupComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDSubWidgetComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDScriptComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDTextComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDGaugeComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDButtonComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDDataStoreComponent") != nullptr);
    TE_CHECK(refl.FindClass("HUDBindingComponent") != nullptr);
}

TE_TEST_CASE(UISystemSuite, StarterUIAssets_PureECSLoadAndSpawn)
{
    const char *starters[] = {"Resources/Assets/UI/UI_HUD_Minimal.teasset",
                              "Resources/Assets/UI/UI_MainMenu_Starter.teasset",
                              "Resources/Assets/UI/UI_PauseMenu_Starter.teasset"};
    for (const char *p : starters)
    {
        if (!TEFileSystem::Exists(p))
            continue;
        EntityManager em;
        const EntityID root = UIAsset::SpawnAssetIntoECS(em, p);
        TE_CHECK(root != 0);
        UIAsset::DespawnFromECS(em, root);
    }
}

TE_TEST_CASE(UISystemSuite, ViewModelAsset_PropertySpecRoundTrip)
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

TE_TEST_CASE(UISystemSuite, SampleShowcase_AllUIAssetsLoadAndSpawn)
{
    const TEString uiRoot = "Samples/SampleShowcase/TScript/Assets/UI";
    if (!TEFileSystem::Exists(uiRoot))
        return;

    const TEString scenePath = "Samples/SampleShowcase/TScript/Assets/Scenes/UIShowcase.teasset";
    TE_CHECK(TEFileSystem::Exists(scenePath));
    TE_CHECK(TEFileSystem::ReadAllText(scenePath).StartsWith("Scene: UIShowcase"));

    TEArray<TEString> files = TEFileSystem::GetFiles(uiRoot, ".teasset", true);
    TE_CHECK(files.Num() >= 60u);

    uint32 uiCount = 0;
    uint32 vmCount = 0;
    for (size_t i = 0; i < files.Num(); ++i)
    {
        const TEString &p = files[i];
        const TEString text = TEFileSystem::ReadAllText(p);
        TE_CHECK(!text.IsEmpty());
        // Zero legacy Node: lines and zero machine-local drive paths allowed
        TE_CHECK(text.Find("\nNode: ") < 0);
        TE_CHECK(text.Find("E:\\") < 0);
        TE_CHECK(text.Find("C:\\") < 0);

        if (text.StartsWith("ViewModelAsset:"))
        {
            ViewModelAsset vm;
            TE_CHECK(vm.LoadFromFile(p));
            TE_CHECK(!vm.GetFields().IsEmpty());
            ++vmCount;
        }
        else if (text.StartsWith("UIAsset:"))
        {
            EntityManager em;
            UIAsset asset;
            TE_CHECK(asset.LoadFromFile(p));
            const EntityID root = asset.SpawnIntoECS(em);
            TE_CHECK(root != 0);
            UIAsset::DespawnFromECS(em, root);
            ++uiCount;
        }
    }
    TE_CHECK_EQ(vmCount, 5u);
    TE_CHECK(uiCount >= 44u);
}

TE_TEST_CASE(UISystemSuite, UIMaterialRenderer_DeferredRenderThreadSafety)
{
    UIMaterialRenderer::ClearCaches();
    TE_CHECK(!UIMaterialRenderer::FlushPendingRenders());

    const TEString matPath = "Samples/SampleShowcase/TScript/Assets/Materials/UI/MAT_UI_FrostedGlass.teasset";
    const TEColor tint(0.5f, 0.75f, 1.0f, 1.0f);

    // First call from WidgetThread context: queues request and returns fallback tint without GPU access.
    const UIMaterialRenderResult first = UIMaterialRenderer::Render(matPath, 200u, 100u, 0.0f, tint, 6.0f);
    TE_CHECK(!first.HasGPUTexture());
    TE_CHECK(Abs(first.FallbackColor.r - tint.r) < 0.001f);
    TE_CHECK(Abs(first.FallbackColor.g - tint.g) < 0.001f);
    TE_CHECK(Abs(first.FallbackColor.b - tint.b) < 0.001f);

    if (TEFileSystem::Exists(matPath))
    {
        // RenderThread flush loads CPU metadata cleanly even without an initialized GPU device.
        TE_CHECK(UIMaterialRenderer::FlushPendingRenders());
        // Queue is drained; a repeated flush is a no-op.
        TE_CHECK(!UIMaterialRenderer::FlushPendingRenders());
        // Subsequent WidgetThread lookup hits the cache (updated FallbackColor) without re-enqueueing.
        const UIMaterialRenderResult cached = UIMaterialRenderer::Render(matPath, 200u, 100u, 0.0f, tint, 6.0f);
        TE_CHECK(!cached.HasGPUTexture());
        TE_CHECK(cached.FallbackColor.a < tint.a);
        TE_CHECK(!UIMaterialRenderer::FlushPendingRenders());
    }
    else
    {
        UIMaterialRenderer::FlushPendingRenders();
    }

    UISystemPipeline::ClearAssetCaches();
    TE_CHECK(!UISystemPipeline::FlushRenderThreadWork());
}

TE_TEST_CASE(UISystemSuite, ShowcaseShell_TabClicksToggleScreens)
{
    const TEString sampleAssets = "Samples/SampleShowcase/TScript/Assets";
    const TEString shellPath = sampleAssets + "/UI/Demos/UI_Showcase_Shell.teasset";
    const TEString scenePath = sampleAssets + "/Scenes/UIShowcase.teasset";
    if (!TEFileSystem::Exists(shellPath) || !TEFileSystem::Exists(scenePath))
        return;

    // Scene hosts only one UI entity (UI_Showcase_Shell); screens live on its ScreenStack.
    const TEString sceneText = TEFileSystem::ReadAllText(scenePath);
    TE_CHECK(sceneText.Find("Tag: UI_Showcase_Shell") >= 0);
    TE_CHECK(sceneText.Find("Tag: Screen_HUD") < 0);
    TE_CHECK(sceneText.Find("Tag: Screen_Menu") < 0);

    // Shell script uses UI.PushScreen(...) for active stack memory.
    const TEString shellText = TEFileSystem::ReadAllText(shellPath);
    TE_CHECK(shellText.Find("UI.PushScreen(\"UI/HUD/UI_HUD_ActionRPG.teasset\")") >= 0);
    TE_CHECK(shellText.Find("UI.PushScreen(\"UI/Menus/UI_Menu_MainFantasy.teasset\")") >= 0);
    TE_CHECK(shellText.Find("UI.PushScreen(\"UI/Inventory/UI_Inv_GridPanel.teasset\")") >= 0);
    TE_CHECK(shellText.Find("UI.PushScreen(\"UI/Demos/UI_Demo_ControlsBoard.teasset\")") >= 0);

    UISystemPipeline::ResetRuntimeState();
    EntityManager em;

    const EntityID shellRoot = UIAsset::SpawnAssetIntoECS(em, shellPath, 0);
    TE_CHECK(shellRoot != 0);

    // Override script paths to repo-relative paths since no active Project exists in headless tests.
    auto *sc = em.GetComponent<HUDScriptComponent>(shellRoot);
    TE_CHECK(sc != nullptr);
    sc->ScriptSource = "on_ready() { UI.PushScreen(\"" + sampleAssets +
                       "/UI/HUD/UI_HUD_ActionRPG.teasset\"); }\n"
                       "on_button_click(action) {\n"
                       "    if (action == \"Showcase_Tab_Menu\") { UI.PushScreen(\"" +
                       sampleAssets +
                       "/UI/Menus/UI_Menu_MainFantasy.teasset\"); }\n"
                       "    if (action == \"Showcase_Tab_Inventory\") { UI.PushScreen(\"" +
                       sampleAssets +
                       "/UI/Inventory/UI_Inv_GridPanel.teasset\"); }\n"
                       "    if (action == \"Showcase_Tab_Controls\") { UI.SwitchScreen(\"" +
                       sampleAssets +
                       "/UI/Demos/UI_Demo_ControlsBoard.teasset\"); }\n"
                       "    if (action == \"Showcase_Back\") { UI.PopScreen(); }\n"
                       "}\n";

    auto checkTopScreen = [&](size_t expectedDepth, const char *expectedTag) -> EntityID
    {
        TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(shellRoot)), expectedDepth);
        const uint64_t activeId = UINavSystem::GetActiveScreen(em, static_cast<uint64_t>(shellRoot));
        TE_CHECK(activeId != 0 && em.IsValid(static_cast<EntityID>(activeId)));
        const auto *tag = em.GetComponent<TagComponent>(static_cast<EntityID>(activeId));
        const auto *cv = em.GetComponent<HUDCanvasComponent>(static_cast<EntityID>(activeId));
        const auto *rc = em.GetComponent<HUDRectComponent>(static_cast<EntityID>(activeId));
        TE_CHECK(tag && tag->Tag == expectedTag);
        TE_CHECK(cv && cv->Visible && cv->Active);
        TE_CHECK(rc && rc->Visible);
        return static_cast<EntityID>(activeId);
    };

    const EntityID tabMenu = FindEntityByTag(em, "Tab_Menu");
    const EntityID tabInv = FindEntityByTag(em, "Tab_Inventory");
    const EntityID tabCtrl = FindEntityByTag(em, "Tab_Controls");
    TE_CHECK(tabMenu != 0 && tabInv != 0 && tabCtrl != 0);

    // Push builds real back-history: [HUD] -> [HUD, Menu] -> [HUD, Menu, Inv]
    HUDScriptSystem::Tick(em, 0.016f, nullptr);
    const EntityID hudId = checkTopScreen(1u, "HUDRoot");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(hudId)->Parent, shellRoot);

    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(tabMenu), "Showcase_Tab_Menu");
    const EntityID menuId = checkTopScreen(2u, "MenuRoot");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(menuId)->Parent, shellRoot);
    TE_CHECK(em.IsValid(hudId) && !em.GetComponent<HUDCanvasComponent>(hudId)->Visible);

    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(tabInv), "Showcase_Tab_Inventory");
    const EntityID invId = checkTopScreen(3u, "InvRoot");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(invId)->Parent, shellRoot);
    TE_CHECK(em.IsValid(menuId) && !em.GetComponent<HUDCanvasComponent>(menuId)->Visible);

    // Re-clicking the active top tab is a no-op (no duplicate spawn or depth growth).
    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(tabInv), "Showcase_Tab_Inventory");
    TE_CHECK_EQ(checkTopScreen(3u, "InvRoot"), invId);

    // Re-pushing an earlier screen promotes it in place without spawning a duplicate entity.
    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(tabMenu), "Showcase_Tab_Menu");
    TE_CHECK_EQ(checkTopScreen(3u, "MenuRoot"), menuId);
    TE_CHECK(em.IsValid(invId) && !em.GetComponent<HUDCanvasComponent>(invId)->Visible);
    size_t menuRootCount = 0;
    ComponentQuery<TagComponent>(em).ForEach(
        [&](EntityID, TagComponent &t)
        {
            if (t.Tag == "MenuRoot")
                ++menuRootCount;
        });
    TE_CHECK_EQ(menuRootCount, 1u);

    // SwitchScreen replaces only the top entry (depth stays 3, old top despawned)
    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(tabCtrl), "Showcase_Tab_Controls");
    const EntityID demoId = checkTopScreen(3u, "DemoRoot");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(demoId)->Parent, shellRoot);
    TE_CHECK(!em.IsValid(menuId));

    // PopScreen despawns top and restores previous screens from stack memory: [HUD, Inv] -> [HUD]
    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(shellRoot), "Showcase_Back");
    TE_CHECK(!em.IsValid(demoId));
    checkTopScreen(2u, "InvRoot");

    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(shellRoot), "Showcase_Back");
    TE_CHECK(!em.IsValid(invId));
    checkTopScreen(1u, "HUDRoot");

    // Verify lazy spawn path for UI.SetWidgetVisible on hidden UIWidgetComponent entities.
    const EntityID lazyOwner = em.CreateEntity();
    em.AddComponent<TagComponent>(lazyOwner)->Tag = "LazyScreen";
    auto *wc = em.AddComponent<UIWidgetComponent>(lazyOwner);
    wc->Visible = false;
    wc->UIAssetPath = sampleAssets + "/UI/Menus/UI_Menu_MainFantasy.teasset";
    sc->ScriptSource +=
        "on_button_click(action) { if (action == \"TestLazy\") { UI.SetWidgetVisible(\"LazyScreen\", true); } }\n";
    HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(shellRoot), "TestLazy");
    TE_CHECK(em.GetComponent<UIWidgetComponent>(lazyOwner)->Visible);
    TE_CHECK(FindEntityByTag(em, "MenuRoot") != 0);
    UISystemPipeline::ResetRuntimeState();
}

TE_TEST_CASE(UISystemSuite, TimeHUDNav_ConfigurableBackAction)
{
    EntityManager em;
    const EntityID host = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(host);
    em.AddComponent<HUDRectComponent>(host);
    em.GetComponent<HUDCanvasComponent>(host)->Visible = true;
    em.GetComponent<HUDCanvasComponent>(host)->Active = true;
    em.GetComponent<HUDCanvasComponent>(host)->AutoHandleBackButton = true;
    em.GetComponent<HUDRectComponent>(host)->Visible = true;

    const EntityID screenA = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(screenA);
    em.AddComponent<HUDRectComponent>(screenA);
    em.GetComponent<HUDCanvasComponent>(screenA)->AutoHandleBackButton = true;

    const EntityID screenB = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(screenB);
    em.AddComponent<HUDRectComponent>(screenB);
    em.GetComponent<HUDCanvasComponent>(screenB)->AutoHandleBackButton = true;

    const EntityID screenC = em.CreateEntity();
    em.AddComponent<HUDCanvasComponent>(screenC);
    em.AddComponent<HUDRectComponent>(screenC);
    em.GetComponent<HUDCanvasComponent>(screenC)->AutoHandleBackButton = true;

    UINavSystem::PushScreen(em, static_cast<uint64_t>(host), static_cast<uint64_t>(screenA));
    UINavSystem::PushScreen(em, static_cast<uint64_t>(host), static_cast<uint64_t>(screenB));
    UINavSystem::PushScreen(em, static_cast<uint64_t>(host), static_cast<uint64_t>(screenC));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 3u);

    InputStateComponent inputState;
    InputRouting::SetActiveState(&inputState);
    InputSurface surface;
    surface.Min = {0.0f, 0.0f};
    surface.Size = {1280.0f, 720.0f};
    surface.IsGameplayActive = true;
    InputRouting::SetActiveSurface(surface);
    TimeHUDNav::SetActiveEntityManager(&em);
    const InputProcessorDesc proc = TimeHUDNav::BuildInputProcessorDesc();

    auto sendKey = [&](KeyCode code) -> bool
    {
        KeyPressedEvent ev(code, false);
        return proc.HandleEventFn(ev, surface) == EInputConsumeResult::Consumed;
    };

    // 1. Default fallback: no UI_Back binding -> Escape pops screenC -> screenB
    TE_CHECK(sendKey(Key::Escape));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 2u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, static_cast<uint64_t>(host)), static_cast<uint64_t>(screenB));

    // 2. Explicit UI_Back binding overrides default Escape: Backspace pops, Escape does not
    auto mappingCtx = CreateRef<InputMappingContext>("TestUI");
    ActionKeyMapping backMap;
    backMap.Action = InputAction("UI_Back", EInputActionValueType::Digital);
    backMap.BindingType = EInputBindingType::Keyboard;
    backMap.Code = static_cast<uint32>(Key::Backspace);
    mappingCtx->AddMapping(backMap);
    InputRouting::AddMappingContext(mappingCtx, 10);

    TE_CHECK(!sendKey(Key::Escape));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 2u);
    TE_CHECK(sendKey(Key::Backspace));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 1u);
    TE_CHECK_EQ(UINavSystem::GetActiveScreen(em, static_cast<uint64_t>(host)), static_cast<uint64_t>(screenA));

    // 3. Remapper override: remap UI_Back from Backspace to Q
    auto remapper = CreateRef<InputRemapper>();
    remapper->SetRemap("TestUI", "UI_Back", Key::Q);
    InputRouting::SetRemapper(remapper);

    TE_CHECK(!sendKey(Key::Backspace));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 1u);
    TE_CHECK(sendKey(Key::Q));
    TE_CHECK_EQ(UINavSystem::GetScreenStackDepth(em, static_cast<uint64_t>(host)), 0u);

    TimeHUDNav::SetActiveEntityManager(nullptr);
    InputRouting::SetActiveState(nullptr);
}

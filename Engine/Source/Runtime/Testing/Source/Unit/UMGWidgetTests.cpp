#include "PreRequisites.h"
#include "UIAnchor.hpp"
#include "UIWidget.hpp"
#include "UIWidgetRegistry.hpp"
#include "UIAsset.hpp"
#include "ViewModelAsset.hpp"
#include "TEViewModel.hpp"
#include "Reflection/TEReflection.hpp"
#include "Widgets/UIContainers.hpp"
#include "Widgets/UICoreWidgets.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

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
    TE_CHECK_EQ(rectC.x, 300.0f); // 800 * 0.5 - 200 * 0.5 = 300
    TE_CHECK_EQ(rectC.y, 250.0f); // 600 * 0.5 - 100 * 0.5 = 250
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
    TE_CHECK_EQ(rectS.z, 780.0f); // 800 - 10 - 10 = 780
    TE_CHECK_EQ(rectS.w, 580.0f); // 600 - 10 - 10 = 580
}

TE_TEST_CASE(UMGWidgetSuite, UMG_CommonUIActivationAndModalStack)
{
    auto root = CreateRef<UIWidget>("RootWidget");
    TE_CHECK(!root->IsActivated());

    // Activation Lifecycle
    root->Activate();
    TE_CHECK(root->IsActivated());

    // Screen Stack
    auto modal1 = CreateRef<UIWidget>("PauseMenu");
    auto modal2 = CreateRef<UIWidget>("SettingsMenu");

    root->PushScreen(modal1);
    TE_CHECK_EQ(root->GetScreenStackDepth(), 1u);
    TE_CHECK_EQ(root->GetActiveScreen(), modal1);
    TE_CHECK(modal1->IsActivated());

    root->PushScreen(modal2);
    TE_CHECK_EQ(root->GetScreenStackDepth(), 2u);
    TE_CHECK_EQ(root->GetActiveScreen(), modal2);
    TE_CHECK(modal2->IsActivated());

    // Pop top screen
    root->PopScreen();
    TE_CHECK_EQ(root->GetScreenStackDepth(), 1u);
    TE_CHECK_EQ(root->GetActiveScreen(), modal1);

    root->PopScreen();
    TE_CHECK_EQ(root->GetScreenStackDepth(), 0u);
    TE_CHECK_EQ(root->GetActiveScreen(), nullptr);

    root->Deactivate();
    TE_CHECK(!root->IsActivated());
}

TE_TEST_CASE(UMGWidgetSuite, UMG_StackBoxAndHierarchySearch)
{
    auto root = CreateRef<UIBorder>();
    auto stack = CreateRef<UIStackBox>(EUIStackOrientation::Vertical, 8.0f, "MainStack");
    auto btn1 = CreateRef<UIButton>("Play", TEVector2(100, 30), "BtnPlay");
    auto btn2 = CreateRef<UIButton>("Options", TEVector2(100, 30), "BtnOptions");

    stack->AddChild(btn1);
    stack->AddChild(btn2);
    root->AddChild(stack);

    // Test Recursive FindWidget
    auto foundPlay = root->FindWidget("BtnPlay");
    TE_CHECK(foundPlay != nullptr);
    TE_CHECK_EQ(foundPlay->GetID(), "BtnPlay");

    auto foundOptions = root->FindWidget("BtnOptions");
    TE_CHECK(foundOptions != nullptr);
    TE_CHECK_EQ(foundOptions->GetID(), "BtnOptions");

    auto foundNonExistent = root->FindWidget("DoesNotExist");
    TE_CHECK(foundNonExistent == nullptr);

    // Test TScript Binding and Event Hook
    btn1->SetTScriptBinding("Scripts/UI/MenuController.teasset");
    TE_CHECK_EQ(btn1->GetTScriptBinding(), "Scripts/UI/MenuController.teasset");
}

TE_TEST_CASE(UMGWidgetSuite, UMG_WidgetRegistryAllRegistered)
{
    auto &reg = UIWidgetRegistry::Get();
    const auto &all = reg.GetAll();
    TE_CHECK(all.Num() >= 20u);

    const char *expected[] = {"UIButton",    "UIText",        "UIImage",     "UICanvasPanel", "UIGridPanel",
                              "UISpacer",    "UIBorder",      "UIScrollBox", "UIStackBox",    "UISizeBox",
                              "UISlider",    "UICheckBox",    "UIComboBox",  "UITextBox",     "UIToggleSwitch",
                              "UISearchBar", "UIProgressBar", "UITileView",  "UITreeView",    "UICodeEdit"};
    for (const char *name : expected)
    {
        auto w = reg.Create(name, TEString("Test_") + name);
        TE_CHECK(w != nullptr);
    }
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

    // Child CDO: HealthBar.teasset with exposed variable Label = "CDO_Default"
    UIAsset healthBar("HealthBar");
    UIAssetVariableDef varDef;
    varDef.Name = "Label";
    varDef.Value = DataPropertyValue::FromString(EDataPropertyType::String, "CDO_Default", "String");
    healthBar.GetVariablesMutable().Add(varDef);

    UIWidgetNodeDef hbRoot;
    hbRoot.Type = "UIText";
    hbRoot.ID = "HealthLabel";
    hbRoot.ParentIndex = -1;
    hbRoot.Bindings.Add({"Text", "Label", false});
    healthBar.AddNode(hbRoot);
    TE_CHECK(healthBar.SaveToFile(childPath));

    // Parent: PlayerHUD.teasset embeds HealthBar.teasset with instance override Label = "Override_99"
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

    // Instantiate parent and verify override took effect without mutating child CDO on disk
    auto tree = hud.InstantiateWidgetTree();
    TE_CHECK(tree != nullptr);
    auto labelWidget = tree->FindWidget("HealthLabel");
    TE_CHECK(labelWidget != nullptr);
    if (auto *vm = labelWidget->GetViewModel().get())
        TE_CHECK_EQ(vm->GetFieldValue("Label").ToString(), "Override_99");

    // Child CDO on disk must remain untouched
    UIAsset verifyCDO;
    TE_CHECK(verifyCDO.LoadFromFile(childPath));
    TE_CHECK_EQ(verifyCDO.GetVariables().Num(), 1u);
    TE_CHECK_EQ(verifyCDO.GetVariables()[0].Value.ToString(), "CDO_Default");

    // Cycle guard: self-referencing asset must terminate cleanly
    TESet<TEString> visited;
    visited.Add(childPath);
    UIWidgetNodeDef cycleNode;
    cycleNode.Type = "UISubWidget";
    cycleNode.ID = "SelfCycle";
    cycleNode.ParentIndex = -1;
    cycleNode.SubWidgetAssetPath = childPath;
    UIAsset cyclic("Cyclic");
    cyclic.AddNode(cycleNode);
    auto cycleTree = cyclic.InstantiateWidgetTree(0, &visited);
    TE_CHECK(cycleTree != nullptr);

    TEFileSystem::Remove(childPath);
    TEFileSystem::Remove(parentPath);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_ViewModelListenUpdateBroadcastAPI)
{
    auto vm = CreateRef<TEViewModel>();
    int singleCount = 0;
    double lastHealth = 0.0;
    uint64_t hSingle = vm->Listen("Health",
                                  [&](const TScriptValue &val)
                                  {
                                      singleCount++;
                                      lastHealth = val.AsNumber();
                                  });

    int allCount = 0;
    TEString lastField;
    uint64_t hAll = vm->ListenAll(
        [&](const TEString &f, const TScriptValue &)
        {
            allCount++;
            lastField = f;
        });

    TE_CHECK(vm->UpdateField("Health", TScriptValue::Number(100.0)));
    TE_CHECK_EQ(singleCount, 1);
    TE_CHECK_EQ(allCount, 1);
    TE_CHECK_EQ(lastHealth, 100.0);
    TE_CHECK_EQ(lastField, "Health");

    // Duplicate value must NOT fire notification
    TE_CHECK(!vm->UpdateField("Health", TScriptValue::Number(100.0)));
    TE_CHECK_EQ(singleCount, 1);

    // Deferred batched update with TEInlineBitset
    TE_CHECK(vm->UpdateField("Health", TScriptValue::Number(60.0), false));
    TE_CHECK(vm->HasDirtyFields());
    TE_CHECK_EQ(singleCount, 1);
    vm->FlushNotifications();
    TE_CHECK(!vm->HasDirtyFields());
    TE_CHECK_EQ(singleCount, 2);
    TE_CHECK_EQ(lastHealth, 60.0);

    // Explicit BroadcastFieldChanged + BroadcastAll
    vm->BroadcastFieldChanged("Health");
    TE_CHECK_EQ(singleCount, 3);
    vm->BroadcastAll();
    TE_CHECK_EQ(singleCount, 4);

    // Unlisten stops further callbacks
    vm->Unlisten(hSingle);
    vm->Unlisten(hAll);
    vm->SetFieldValue("Health", TScriptValue::Number(25.0));
    TE_CHECK_EQ(singleCount, 4);
    TE_CHECK_EQ(allCount, 4);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_ViewModelLiveBindingUpdatesChildren)
{
    auto root = CreateRef<UIBorder>(TEOption<TEVector4>(), TEOption<TEVector4>(), TEOption<float>(), "Root");
    auto hpText = CreateRef<UIText>("HPText");
    auto hpBar = CreateRef<UIProgressBar>("HPBar");

    UIBindingEntry textBind;
    textBind.TargetProperty = "Text";
    textBind.SourceField = "Health";
    textBind.Op = EUIBindingOp::FormatText;
    textBind.FormatParam = "{0} HP";
    hpText->AddBinding(textBind);

    UIBindingEntry barBind;
    barBind.TargetProperty = "Percent";
    barBind.SourceField = "Health";
    barBind.Op = EUIBindingOp::Normalize;
    barBind.ParamA = 100.0f;
    hpBar->AddBinding(barBind);

    UIBindingEntry visBind;
    visBind.TargetProperty = "Visible";
    visBind.SourceField = "IsAlive";
    visBind.Op = EUIBindingOp::BoolToVisible;
    hpBar->AddBinding(visBind);

    root->AddChild(hpText);
    root->AddChild(hpBar);

    auto vm = CreateRef<TEViewModel>();
    vm->SetFieldValue("Health", TScriptValue::Number(80.0), false);
    vm->SetFieldValue("IsAlive", TScriptValue::Bool(true), false);
    root->SetViewModel(vm);

    // Initial sync
    TE_CHECK_EQ(hpText->GetText(), "80 HP");
    TE_CHECK(Abs(hpBar->GetPercent() - 0.8f) < 0.001f);
    TE_CHECK(hpBar->IsVisible());

    // Live push AFTER instantiation MUST propagate from root to children
    vm->SetFieldValue("Health", TScriptValue::Number(35.0));
    TE_CHECK_EQ(hpText->GetText(), "35 HP");
    TE_CHECK(Abs(hpBar->GetPercent() - 0.35f) < 0.001f);

    vm->SetFieldValue("IsAlive", TScriptValue::Bool(false));
    TE_CHECK(!hpBar->IsVisible());
}

TE_TEST_CASE(UMGWidgetSuite, UMG_NamedMultiViewModelsAndOps)
{
    auto root = CreateRef<UIBorder>(TEOption<TEVector4>(), TEOption<TEVector4>(), TEOption<float>(), "HUD");
    auto coinsTxt = CreateRef<UIText>("CoinsTxt");
    UIBindingEntry bCoins;
    bCoins.TargetProperty = "Text";
    bCoins.SourceField = "Player.Coins";
    bCoins.Op = EUIBindingOp::FormatText;
    bCoins.FormatParam = "{0}G";
    coinsTxt->AddBinding(bCoins);
    root->AddChild(coinsTxt);

    auto playerVM = CreateRef<TEViewModel>();
    playerVM->SetFieldValue("Coins", TScriptValue::Number(120.0), false);
    root->BindViewModel("Player", playerVM);
    TE_CHECK_EQ(coinsTxt->GetText(), "120G");

    playerVM->SetFieldValue("Coins", TScriptValue::Number(250.0));
    TE_CHECK_EQ(coinsTxt->GetText(), "250G");

    // Verify all EUIBindingOp conversions
    UIBindingEntry opInv;
    opInv.Op = EUIBindingOp::InvertBool;
    TE_CHECK(!UIWidget::ApplyBindingOp(opInv, TScriptValue::Bool(true)).AsBool());

    UIBindingEntry opNeg;
    opNeg.Op = EUIBindingOp::Negate;
    TE_CHECK_EQ(UIWidget::ApplyBindingOp(opNeg, TScriptValue::Number(12.0)).AsNumber(), -12.0);

    UIBindingEntry opScale;
    opScale.Op = EUIBindingOp::ScaleOffset;
    opScale.ParamA = 2.0f;
    opScale.ParamB = 5.0f;
    TE_CHECK_EQ(UIWidget::ApplyBindingOp(opScale, TScriptValue::Number(10.0)).AsNumber(), 25.0);

    UIBindingEntry opClamp;
    opClamp.Op = EUIBindingOp::Clamp;
    opClamp.ParamA = 0.0f;
    opClamp.ParamB = 1.0f;
    TE_CHECK_EQ(UIWidget::ApplyBindingOp(opClamp, TScriptValue::Number(3.5)).AsNumber(), 1.0);
}

TE_TEST_CASE(UMGWidgetSuite, UMG_ViewModelAssetRoundTripAndReflection)
{
    const TEString vmPath = "TempTest_PlayerVM.teasset";
    ViewModelAsset vmAsset("PlayerVM");
    ViewModelFieldDef f;
    f.Name = "Gold";
    f.Value.Type = EDataPropertyType::Float;
    f.Value.FloatVal = 42.0f;
    vmAsset.AddField(f);
    TE_CHECK(vmAsset.SaveToFile(vmPath));

    auto rtVM = ViewModelAsset::CreateFromPath(vmPath);
    TE_CHECK(rtVM != nullptr);
    TE_CHECK(rtVM->HasField("Gold"));
    TE_CHECK_EQ(rtVM->GetFieldValue("Gold").AsNumber(), 42.0);
    TEFileSystem::Remove(vmPath);

    // Optional ViewModel: UIAsset with 0 vars and no VM type allocates NO TEViewModel
    UIAsset emptyUI("StaticCard");
    UIWidgetNodeDef r;
    r.Type = "UIBorder";
    r.ID = "CardRoot";
    r.ParentIndex = -1;
    emptyUI.AddNode(r);
    auto staticTree = emptyUI.InstantiateWidgetTree();
    TE_CHECK(staticTree != nullptr);
    TE_CHECK(staticTree->GetViewModel() == nullptr);

    // True TEReflectionRegistry registration for UIWidget & core subclasses
    auto &refl = TEReflectionRegistry::Get();
    TE_CHECK(refl.FindClass("UIWidget") != nullptr);
    TE_CHECK(refl.FindClass("UIText") != nullptr);
    TE_CHECK(refl.FindClass("UIProgressBar") != nullptr);
    TE_CHECK(refl.FindClass("UIButton") != nullptr);
    TE_CHECK(refl.FindClass("UIImage") != nullptr);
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

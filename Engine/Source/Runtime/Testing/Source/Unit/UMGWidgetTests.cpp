#include "PreRequisites.h"
#include "UIAnchor.hpp"
#include "UIWidget.hpp"
#include "Widgets/UIContainers.hpp"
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
    btn1->SetTScriptBinding("Scripts/UI/MenuController.tscript");
    TE_CHECK_EQ(btn1->GetTScriptBinding(), "Scripts/UI/MenuController.tscript");
}

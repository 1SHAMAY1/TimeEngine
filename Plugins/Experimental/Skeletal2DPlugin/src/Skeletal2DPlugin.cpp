#include "Skeletal2DPlugin.hpp"
#include "AssetEditorRegistry.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/SkeletalAnimationEditorMode.hpp"
#include "Editor/SkeletalTimelinePanel.hpp"

void Skeletal2DPlugin::OnLoad()
{
    TE_CORE_INFO("[Skeletal2DPlugin] Initializing Skeletal2DPlugin...");

    // 1. Register Skeletal Rig Editor Mode in pure-ECS EditorWorld
    auto mode = CreateRef<SkeletalAnimationEditorMode>();
    EditorModeComponent desc;
    desc.ModeId = mode->GetName();
    desc.Name = mode->GetName();
    desc.Icon = mode->GetIcon();
    desc.WorkspaceWindowName = mode->GetWorkspaceWindowName();
    desc.WantsFullscreen = mode->WantsFullscreenWorkspace();
    desc.PanelPolicyFn = [](const TEString &) { return false; };
    desc.OnEnterFn = [mode]() { mode->OnEnter(); };
    desc.OnUpdateFn = [mode](float dt) { mode->OnUpdate(dt); };
    desc.OnTimeGUIRenderFn = [mode]() { mode->OnTimeGUIRender(); };
    desc.OnExitFn = [mode]() { mode->OnExit(); };
    desc.OnShortcutFn = [mode](const TEString &id) { return mode->OnShortcut(id); };
    EditorWorld::RegisterMode(desc);
    TE_CORE_INFO("[Skeletal2DPlugin] Registered SkeletalAnimationEditorMode in EditorWorld.");

    // 2. Register SkeletalData (.teasset) Asset Editor descriptor in pure-ECS EditorWorld
    EditorWorld::RegisterAssetEditor(BuildSkeletalDataEditorDesc());
    TE_CORE_INFO("[Skeletal2DPlugin] Registered SkeletalData descriptor in EditorWorld.");

    TE_CORE_INFO("[Skeletal2DPlugin] Skeletal2DPlugin loaded successfully.");
}

void Skeletal2DPlugin::OnUnload()
{
    TE_CORE_INFO("[Skeletal2DPlugin] Unloading Skeletal2DPlugin...");
    EditorWorld::UnregisterAssetEditor("SkeletalData");
    EditorWorld::UnregisterMode("Skeletal Rig");
    TE_CORE_INFO("[Skeletal2DPlugin] Skeletal2DPlugin unloaded.");
}

void Skeletal2DPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    TEColor bgCol = TEColor::FromRGBA8(42, 40, 10, 255);
    TEColor borderCol = TEColor::FromRGBA8(201, 206, 0, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    // Octahedral bone polygon from root to joint
    TEVector2 r(min.x + 14.0f, max.y - 12.0f);
    TEVector2 j(max.x - 14.0f, min.y + 12.0f);
    TEVector2 mid(min.x + 22.0f, min.y + 24.0f);
    TEVector2 wing1(mid.x - 5.0f, mid.y - 4.0f);
    TEVector2 wing2(mid.x + 5.0f, mid.y + 4.0f);

    TEVector2 bonePts[4] = {r, wing1, j, wing2};
    dl.AddConvexPolyFilled(bonePts, 4, TEColor::FromRGBA8(133, 137, 0, 255));
    dl.AddPolyline(bonePts, 4, TEColor::FromRGBA8(236, 236, 129, 255), 1.5f, true);

    // Joint hubs
    dl.AddCircleFilled(r, 4.0f, TEColor::FromRGBA8(201, 206, 0, 255));
    dl.AddCircle(r, 4.0f, TEColor::FromRGBA8(255, 255, 255, 255), 12, 1.2f);
    dl.AddCircleFilled(j, 3.5f, TEColor::FromRGBA8(196, 239, 85, 255));
    dl.AddCircle(j, 3.5f, TEColor::FromRGBA8(255, 255, 255, 255), 12, 1.2f);

    // Envelope radius arc
    dl.AddCircle(j, 7.0f, TEColor::FromRGBA8(236, 236, 129, 102), 16, 1.0f);
}

TE_DEFINE_PLUGIN(Skeletal2DPlugin);

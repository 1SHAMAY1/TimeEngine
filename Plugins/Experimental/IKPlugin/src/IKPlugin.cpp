#include "IKPlugin.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"

void IKPlugin::OnLoad()
{
    TE_CORE_INFO("[IKPlugin] Initializing 2D IKPlugin...");

    TE_CORE_INFO("[IKPlugin] Registered 2D Solvers: TwoBoneIK2D, FABRIK2D, CCD2D, AimConstraint2D, FootGrounder2D.");
    TE_CORE_INFO("[IKPlugin] 2D IKPlugin loaded successfully.");
}

void IKPlugin::OnUnload()
{
    TE_CORE_INFO("[IKPlugin] Unloading IKPlugin...");
    EditorWorld::UnregisterSettingsPage("Project.Animation.IK");
    TE_CORE_INFO("[IKPlugin] IKPlugin unloaded.");
}

void IKPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    TEColor bgCol = TEColor::FromRGBA8(48, 16, 38, 255);
    TEColor borderCol = TEColor::FromRGBA8(254, 155, 162, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    TEVector2 root(min.x + 10.0f, min.y + 36.0f);
    TEVector2 joint(min.x + 26.0f, min.y + 14.0f);
    TEVector2 effector(min.x + 38.0f, min.y + 34.0f);

    // Bone link lines
    dl.AddLine(root, joint, TEColor::FromRGBA8(168, 121, 253, 255), 3.0f);
    dl.AddLine(joint, effector, TEColor::FromRGBA8(253, 86, 224, 255), 3.0f);

    // Joints
    dl.AddCircleFilled(root, 4.0f, TEColor::FromRGBA8(231, 92, 108, 255));
    dl.AddCircle(root, 4.0f, TEColor::FromRGBA8(255, 255, 255, 255), 12, 1.2f);

    dl.AddCircleFilled(joint, 3.5f, TEColor::FromRGBA8(253, 86, 224, 255));
    dl.AddCircle(joint, 3.5f, TEColor::FromRGBA8(255, 255, 255, 255), 12, 1.2f);

    // Effector target crosshair
    dl.AddCircle(effector, 5.0f, TEColor::FromRGBA8(201, 206, 0, 255), 12, 1.5f);
    dl.AddLine(TEVector2(effector.x - 7.0f, effector.y), TEVector2(effector.x + 7.0f, effector.y),
               TEColor::FromRGBA8(201, 206, 0, 255), 1.2f);
    dl.AddLine(TEVector2(effector.x, effector.y - 7.0f), TEVector2(effector.x, effector.y + 7.0f),
               TEColor::FromRGBA8(201, 206, 0, 255), 1.2f);
}

TE_DEFINE_PLUGIN(IKPlugin);

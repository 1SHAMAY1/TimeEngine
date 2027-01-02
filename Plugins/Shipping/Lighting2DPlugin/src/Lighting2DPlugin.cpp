#include "Lighting2DPlugin.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "MathUtils.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Core/Lighting2DTypes.hpp"

void Lighting2DPlugin::OnLoad()
{
    TE_CORE_INFO("[Lighting2DPlugin] 2D Dynamic Lighting & Ray Tracing Plugin Loaded Successfully.");
}

void Lighting2DPlugin::OnUnload()
{
    TE_CORE_INFO("[Lighting2DPlugin] Unloading 2D Dynamic Lighting & Ray Tracing Plugin...");
    EditorWorld::UnregisterSettingsPage("Project.Rendering.Lighting2D");
}

void Lighting2DPlugin::RegisterTests()
{
    TestRegistry::RegisterTest("Lighting2D", "Light2DDataDefaultAndBounds", false,
                               [](TestContext &ctx)
                               {
                                   Light2DData light;
                                   TE_CHECK_EQ(light.Type, ELight2DType::Point);
                                   TE_CHECK_EQ(light.Position.x, 0.0f);
                                   TE_CHECK_EQ(light.Position.y, 0.0f);
                                   TE_CHECK(light.Radius > 0.0f);
                                   TE_CHECK(light.Intensity > 0.0f);

                                   // Spot light parameters
                                   light.Type = ELight2DType::Spot;
                                   light.InnerAngle = 30.0f;
                                   light.OuterAngle = 60.0f;
                                   TE_CHECK(light.InnerAngle < light.OuterAngle);

                                   // Attenuation calculation safety
                                   float dist = 4.0f;
                                   float atten = 1.0f - (dist / light.Radius);
                                   TE_CHECK(atten >= 0.0f && atten <= 1.0f);
                               });

    TestRegistry::RegisterTest("Lighting2D", "ShadowCasterConfiguration", false,
                               [](TestContext &ctx)
                               {
                                   EShadowCasterType caster = EShadowCasterType::PolygonPoints;
                                   TE_CHECK_EQ(caster, EShadowCasterType::PolygonPoints);

                                   ELightingTechnique tech = ELightingTechnique::SDFRayTracing;
                                   TE_CHECK_EQ(tech, ELightingTechnique::SDFRayTracing);
                               });
}

void Lighting2DPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    float w = max.x - min.x;
    float h = max.y - min.y;
    TEVector2 c = TEVector2(min.x + w * 0.5f, min.y + h * 0.5f);

    TEColor bgCol = TEColor::FromRGBA8(43, 29, 26, 255);
    TEColor borderCol = TEColor::FromRGBA8(15, 196, 241, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    // Radial attenuation glow disks
    dl.AddCircleFilled(c, 18.0f, TEColor::FromRGBA8(18, 156, 243, 34));
    dl.AddCircleFilled(c, 12.0f, TEColor::FromRGBA8(15, 196, 241, 68));
    dl.AddCircleFilled(c, 6.0f, TEColor::FromRGBA8(167, 234, 255, 136));
    dl.AddCircleFilled(c, 3.0f, TEColor::FromRGBA8(255, 255, 255, 255));

    // Radiating light rays
    const float rayDistMin = 9.0f;
    const float rayDistMax = 16.0f;
    for (int i = 0; i < 8; ++i)
    {
        float ang = i * (3.14159265f / 4.0f);
        float cosA = Cos(ang);
        float sinA = Sin(ang);
        TEVector2 r1(c.x + cosA * rayDistMin, c.y + sinA * rayDistMin);
        TEVector2 r2(c.x + cosA * rayDistMax, c.y + sinA * rayDistMax);
        dl.AddLine(r1, r2, TEColor::FromRGBA8(36, 202, 249, 204), 1.5f);
    }
}

TE_DEFINE_PLUGIN(Lighting2DPlugin);

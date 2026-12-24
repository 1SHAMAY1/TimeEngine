#include "PreRequisites.h"
#include "PlayerCameraComponent.hpp"
#include "ParallaxComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "MathUtils.hpp"

TE_TEST_CASE(Camera2DSystem, Camera2D_TraumaShakeAndDecay)
{
    PlayerCameraComponent cam;
    TE_CHECK_EQ(cam.GetTrauma(), 0.0f);

    // 1. Add trauma with saturation clamp
    cam.AddTrauma(0.6f);
    TE_CHECK_EQ(cam.GetTrauma(), 0.6f);
    cam.AddTrauma(0.7f);
    TE_CHECK_EQ(cam.GetTrauma(), 1.0f); // Clamped at 1.0

    // 2. Calculated position during trauma (Trauma^2 power law)
    TEVector2 pos1 = cam.GetCalculatedCameraPosition();
    float mag1 = cam.GetCurrentShakeOffsetMagnitude();
    TE_CHECK(mag1 > 0.0f);

    // 3. Tick linear decay
    cam.TraumaDecayRate = 1.0f;
    cam.Tick(0.5f); // decays 1.0 -> 0.5
    TE_CHECK(Abs(cam.GetTrauma() - 0.5f) < 0.01f);

    // At trauma = 0.5, magnitude is proportional to 0.5^2 = 0.25
    float mag2 = cam.GetCurrentShakeOffsetMagnitude();
    TE_CHECK(Abs(mag2 - 0.25f * cam.MaxShakeOffset) < 0.01f);

    cam.Tick(0.6f); // decays 0.5 -> 0.0
    TE_CHECK_EQ(cam.GetTrauma(), 0.0f);
    TE_CHECK_EQ(cam.GetCurrentShakeOffsetMagnitude(), 0.0f);
}

TE_TEST_CASE(Camera2DSystem, Camera2D_DeflectionSpringRecovery)
{
    PlayerCameraComponent cam;
    cam.Deflect(TEVector2(10.0f, -5.0f), 4.0f);

    TEVector2 pos = cam.GetCalculatedCameraPosition();
    TE_CHECK(Abs(pos.x - 10.0f) < 0.01f);
    TE_CHECK(Abs(pos.y - (-5.0f)) < 0.01f);

    // Tick recovery
    cam.Tick(0.1f);
    TEVector2 posAfter = cam.GetCalculatedCameraPosition();
    TE_CHECK(posAfter.x < 10.0f);
    TE_CHECK(posAfter.y > -5.0f);
}

TE_TEST_CASE(Camera2DSystem, Camera2D_PixelPerfectSnapping)
{
    PlayerCameraComponent cam;
    cam.bPixelPerfect = true;
    cam.PixelsPerUnit = 16.0f; // 1 unit = 16 pixels -> subpixels rounded to increments of 1/16 = 0.0625

    cam.Deflect(TEVector2(1.0333f, 2.0888f), 0.0f);
    TEVector2 snapped = cam.GetCalculatedCameraPosition();

    // 1.0333 * 16 = 16.5328 -> round to 17 -> 17 / 16 = 1.0625
    TE_CHECK(Abs(snapped.x - 1.0625f) < 0.001f);
    // 2.0888 * 16 = 33.4208 -> round to 33 -> 33 / 16 = 2.0625
    TE_CHECK(Abs(snapped.y - 2.0625f) < 0.001f);
}

TE_TEST_CASE(Camera2DSystem, Camera2D_ParallaxLayerOffsetCalculation)
{
    ParallaxComponent parallax;
    parallax.ScrollFactor = TEVector2(0.25f, 0.5f);
    parallax.AutoScrollSpeed = TEVector2(10.0f, 0.0f);
    parallax.bInfiniteRepeatX = true;
    parallax.RepeatBounds = TEVector2(100.0f, 100.0f);

    parallax.Tick(2.0f); // AutoScroll contribution: x = 10 * 2 = 20

    TEVector2 camPos(40.0f, 60.0f);
    TEVector2 layerPos = parallax.CalculateLayerPosition(camPos);

    // Expected X: 40 * (1 - 0.25) + 20 = 30 + 20 = 50.0f
    TE_CHECK(Abs(layerPos.x - 50.0f) < 0.01f);
    // Expected Y: 60 * (1 - 0.5) + 0 = 30.0f
    TE_CHECK(Abs(layerPos.y - 30.0f) < 0.01f);
}

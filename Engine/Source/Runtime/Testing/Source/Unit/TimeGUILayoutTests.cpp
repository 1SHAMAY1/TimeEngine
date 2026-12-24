#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "ImageDiff.hpp"
#include "UIAnchor.hpp"
#include "UIWidget.hpp"

TE_TEST_CASE(GUILayoutSuite, ImageDiff_IdenticalAndDifferingBuffers)
{
    const uint32 width = 4;
    const uint32 height = 4;
    const size_t bytes = width * height * 4;

    TEArray<uint8> expected;
    expected.Resize(bytes);
    for (size_t i = 0; i < bytes; i += 4)
    {
        expected[i + 0] = 64;
        expected[i + 1] = 128;
        expected[i + 2] = 255;
        expected[i + 3] = 255;
    }

    TEArray<uint8> actual = expected;
    auto identicalRes = TEImageDiff::CompareRGBA8(actual, expected, width, height);
    TE_CHECK(identicalRes.IsOk());
    if (identicalRes.IsOk())
    {
        TE_CHECK_EQ(identicalRes.Unwrap().DifferingPixels, 0u);
        TE_CHECK_EQ(identicalRes.Unwrap().RMSE, 0.0f);
    }

    // Mutate one pixel significantly
    actual[0] = 255;
    actual[1] = 0;
    auto diffRes = TEImageDiff::CompareRGBA8(actual, expected, width, height);
    TE_CHECK(diffRes.IsOk());
    if (diffRes.IsOk())
    {
        TE_CHECK_EQ(diffRes.Unwrap().DifferingPixels, 1u);
        TE_CHECK(diffRes.Unwrap().RMSE > 0.0f);
    }

    TEArray<uint8> diffImg = TEImageDiff::BuildDiffImageRGBA8(actual, expected, width, height);
    TE_CHECK_EQ(diffImg.Num(), bytes);
    TE_CHECK_EQ(diffImg[0], 255);
    TE_CHECK_EQ(diffImg[1], 0);
    TE_CHECK_EQ(diffImg[2], 0);
}

TE_TEST_CASE(GUILayoutSuite, WidgetBounds_NoZeroSizeOrOverlap)
{
    const TEVector2 viewport(1280.0f, 720.0f);

    UICanvasSlot headerSlot;
    headerSlot.Anchors = UIAnchor::TopLeft();
    headerSlot.Offsets = UIMargin(0.0f, 0.0f, 1280.0f, 64.0f);
    headerSlot.Alignment = TEVector2(0.0f, 0.0f);

    UICanvasSlot bodySlot;
    bodySlot.Anchors = UIAnchor::TopLeft();
    bodySlot.Offsets = UIMargin(0.0f, 64.0f, 1280.0f, 656.0f);
    bodySlot.Alignment = TEVector2(0.0f, 0.0f);

    const TEVector4 headerRect = headerSlot.ResolveRect(viewport);
    const TEVector4 bodyRect = bodySlot.ResolveRect(viewport);

    // Non-zero dimensions
    TE_CHECK(headerRect.z > 0.0f && headerRect.w > 0.0f);
    TE_CHECK(bodyRect.z > 0.0f && bodyRect.w > 0.0f);

    // No vertical overlap: header bottom <= body top
    TE_CHECK(headerRect.y + headerRect.w <= bodyRect.y);
}

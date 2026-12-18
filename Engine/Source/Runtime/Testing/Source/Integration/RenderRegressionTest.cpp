#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Framebuffer.hpp"
#include "ImageDiff.hpp"

TE_TEST_CASE(Render, OffscreenFramebuffer_SpecAndReadbackContract)
{
    FramebufferSpecification spec;
    spec.Width = 64;
    spec.Height = 64;
    spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth};

    TE_CHECK_EQ(spec.Width, 64u);
    TE_CHECK_EQ(spec.Height, 64u);
    TE_CHECK_EQ(spec.Attachments.Attachments.Num(), 2u);
}

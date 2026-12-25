#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Framebuffer.hpp"
#include "ImageDiff.hpp"
#include "OrthographicCamera.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(Render, OffscreenFramebuffer_GPUVisualRenderAndPNGExport)
{
    FramebufferSpecification spec;
    spec.Width = 256;
    spec.Height = 256;
    spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth};

    TE_CHECK_EQ(spec.Width, 256u);
    TE_CHECK_EQ(spec.Height, 256u);
    TE_CHECK_EQ(spec.Attachments.Attachments.Num(), 2u);

    // Initialize real headless GPU device (DirectX 11 Hardware / WARP)
    if (!RenderCommand::InitHeadless())
    {
        return; // Skip GPU readback only on platforms without headless RHI init
    }

    auto fb = Framebuffer::Create(spec);
    TE_CHECK(fb != nullptr);
    if (!fb)
        return;

    // Build a procedural 64x64 2x2 tile atlas in memory (Green arrow, Blue, Amber, Magenta)
    constexpr uint32 atlasW = 64;
    constexpr uint32 atlasH = 64;
    TEArray<uint32> atlasPixels;
    atlasPixels.Resize(atlasW * atlasH);
    for (uint32 y = 0; y < atlasH; ++y)
    {
        for (uint32 x = 0; x < atlasW; ++x)
        {
            uint32 r = 30, g = 30, b = 30;
            if (x < 32 && y < 32)
            {
                // Tile 0 (top-left): Emerald tile with bright white right-pointing chevron
                r = 46;
                g = 170;
                b = 98;
                int lx = TECast<int>(x);
                int ly = TECast<int>(y);
                if (lx >= 8 && lx <= 24 && Abs(ly - 16) <= (24 - lx) / 2)
                {
                    r = 250;
                    g = 252;
                    b = 255;
                }
            }
            else if (x >= 32 && y < 32)
            {
                r = 56;
                g = 132;
                b = 235; // Tile 1: Sky Blue
            }
            else if (x < 32 && y >= 32)
            {
                r = 235;
                g = 148;
                b = 48; // Tile 2: Amber
            }
            else
            {
                r = 186;
                g = 74;
                b = 212; // Tile 3: Magenta
            }
            atlasPixels[y * atlasW + x] = r | (g << 8) | (b << 16) | (255u << 24);
        }
    }
    auto atlasTex = Texture::Create(atlasW, atlasH, atlasPixels.Data());
    TE_CHECK(atlasTex != nullptr);

    auto renderer = Renderer2D::Create();
    TE_CHECK(renderer != nullptr);
    if (!renderer || !atlasTex)
        return;

    OrthographicCamera camera(-4.0f, 4.0f, -4.0f, 4.0f);

    fb->Bind();
    RenderCommand::SetViewport(0, 0, spec.Width, spec.Height);
    RenderCommand::SetClearColor(TEVector4(0.08f, 0.10f, 0.14f, 1.0f));
    RenderCommand::Clear();

    renderer->BeginFrame(camera.GetViewProjectionMatrix());

    // Row 1: Atlas UV Sub-Rects (Normal, FlipH, FlipV, Rotated 90 deg)
    renderer->DrawQuadSubRect(TEVector2(-2.4f, 2.0f), TEVector2(1.4f, 1.4f), atlasTex,
                              TEVector4(0.0f, 0.0f, 0.5f, 0.5f));
    renderer->DrawQuadSubRect(TEVector2(-0.8f, 2.0f), TEVector2(1.4f, 1.4f), atlasTex,
                              TEVector4(0.5f, 0.0f, 0.0f, 0.5f)); // FlipH
    renderer->DrawQuadSubRect(TEVector2(0.8f, 2.0f), TEVector2(1.4f, 1.4f), atlasTex,
                              TEVector4(0.0f, 0.5f, 0.5f, 0.0f)); // FlipV
    renderer->DrawRotatedQuadSubRect(TEVector2(2.4f, 2.0f), TEVector2(1.4f, 1.4f), 1.5707963f, atlasTex,
                                     TEVector4(0.0f, 0.0f, 0.5f, 0.5f));

    // Row 2: Other 3 tiles sliced from the same 2x2 atlas
    renderer->DrawQuadSubRect(TEVector2(-2.0f, -0.4f), TEVector2(1.5f, 1.5f), atlasTex,
                              TEVector4(0.5f, 0.0f, 1.0f, 0.5f));
    renderer->DrawQuadSubRect(TEVector2(0.0f, -0.4f), TEVector2(1.5f, 1.5f), atlasTex,
                              TEVector4(0.0f, 0.5f, 0.5f, 1.0f));
    renderer->DrawQuadSubRect(TEVector2(2.0f, -0.4f), TEVector2(1.5f, 1.5f), atlasTex,
                              TEVector4(0.5f, 0.5f, 1.0f, 1.0f));

    // Row 3: User-driven ambient/color strip (simulating user TScript sky/horizon/dusk palette)
    renderer->DrawQuad(TEVector2(-2.4f, -2.6f), TEVector2(1.4f, 1.0f), TEColor(0.05f, 0.07f, 0.20f, 1.0f));
    renderer->DrawQuad(TEVector2(-0.8f, -2.6f), TEVector2(1.4f, 1.0f), TEColor(0.88f, 0.48f, 0.22f, 1.0f));
    renderer->DrawQuad(TEVector2(0.8f, -2.6f), TEVector2(1.4f, 1.0f), TEColor(0.42f, 0.68f, 0.96f, 1.0f));
    renderer->DrawQuad(TEVector2(2.4f, -2.6f), TEVector2(1.4f, 1.0f), TEColor(0.75f, 0.30f, 0.38f, 1.0f));

    renderer->EndFrame();
    fb->Unbind();

    TEArray<uint8> pixels;
    TE_CHECK(fb->ReadPixels(0, pixels));
    TE_CHECK_EQ(pixels.Num(), TECast<size_t>(spec.Width * spec.Height * 4));

    // Verify rendered image is non-uniform (actual quads were rasterized onto the GPU RT!)
    uint32 nonBgPixels = 0;
    for (size_t i = 0; i + 3 < pixels.Num(); i += 4)
    {
        if (Abs(TECast<int>(pixels[i]) - 20) > 10 || Abs(TECast<int>(pixels[i + 1]) - 25) > 10)
        {
            nonBgPixels++;
        }
    }
    TE_CHECK(nonBgPixels > 2000u);

    const TEString outPng = "Artifacts/Intermediate/VisualTests/GPU_OffscreenRender.png";
    TE_CHECK(TEImageDiff::SavePNG(outPng, pixels, spec.Width, spec.Height));
    TE_CHECK(TEFileSystem::Exists(outPng));
}

TE_TEST_CASE(Render, Instancing_CPUvsGPUVisualParityAndDrawCalls)
{
    if (!RenderCommand::InitHeadless())
    {
        return;
    }

    FramebufferSpecification spec;
    spec.Width = 256;
    spec.Height = 256;
    spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth};

    auto fb = Framebuffer::Create(spec);
    auto renderer = Renderer2D::Create();
    TE_CHECK(fb != nullptr);
    TE_CHECK(renderer != nullptr);
    if (!fb || !renderer)
        return;

    // 4x4 grid of colored, rotated quads submitted via DrawInstancedQuads
    TEArray<QuadInstanceData2D> quads;
    quads.Reserve(16);
    for (int y = 0; y < 4; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            QuadInstanceData2D inst;
            inst.Position = TEVector(-2.4f + x * 1.6f, -2.4f + y * 1.6f, 0.0f);
            inst.Rotation = static_cast<float>((x + y) % 4) * 0.35f;
            inst.Scale = TEVector2(1.0f, 1.0f);
            inst.Color = TEVector4(0.2f + 0.2f * x, 0.2f + 0.2f * y, 0.7f, 1.0f);
            inst.UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
            inst.TexIndex = 0.0f;
            inst.TilingFactor = 1.0f;
            inst.EntityID = y * 4 + x;
            quads.Add(inst);
        }
    }

    OrthographicCamera camera(-4.0f, 4.0f, -4.0f, 4.0f);

    // 1. Render via CPU path
    fb->Bind();
    RenderCommand::SetViewport(0, 0, spec.Width, spec.Height);
    RenderCommand::SetClearColor(TEVector4(0.05f, 0.05f, 0.08f, 1.0f));
    RenderCommand::Clear();
    renderer->SetInstanceMode(InstanceMode::CPU);
    renderer->BeginFrame(camera.GetViewProjectionMatrix());
    renderer->DrawInstancedQuads(quads, nullptr);
    renderer->EndFrame();
    const auto cpuStats = renderer->GetStats();
    fb->Unbind();

    TEArray<uint8> cpuPixels;
    TE_CHECK(fb->ReadPixels(0, cpuPixels));
    TE_CHECK_EQ(cpuStats.CPUQuadCount, 16u);
    TE_CHECK_EQ(cpuStats.InstancedDrawCalls, 0u);

    // 2. Render identical quads via GPU instancing path
    fb->Bind();
    RenderCommand::SetViewport(0, 0, spec.Width, spec.Height);
    RenderCommand::SetClearColor(TEVector4(0.05f, 0.05f, 0.08f, 1.0f));
    RenderCommand::Clear();
    renderer->SetInstanceMode(InstanceMode::GPU);
    renderer->BeginFrame(camera.GetViewProjectionMatrix());
    renderer->DrawInstancedQuads(quads, nullptr);
    renderer->EndFrame();
    const auto gpuStats = renderer->GetStats();
    fb->Unbind();

    TEArray<uint8> gpuPixels;
    TE_CHECK(fb->ReadPixels(0, gpuPixels));
    TE_CHECK_EQ(gpuStats.GPUInstanceCount, 16u);
    TE_CHECK_EQ(gpuStats.InstancedDrawCalls, 1u);

    // Compare CPU vs GPU rendered output via TEImageDiff
    const auto diffResult = TEImageDiff::CompareRGBA8(gpuPixels, cpuPixels, spec.Width, spec.Height, 6);
    TE_CHECK(diffResult.IsOk());
    if (diffResult.IsOk())
    {
        const ImageDiffResult &diff = diffResult.Value();
        TE_CHECK(diff.DifferingPixels <= (diff.TotalPixels / 100u)); // <= 1% edge rounding tolerance
    }

    // 3. Render 64 SDF circles in 1 instanced draw call
    TEArray<CircleInstanceData2D> circles;
    circles.Reserve(64);
    for (int i = 0; i < 64; ++i)
    {
        CircleInstanceData2D c;
        c.Position = TEVector(-3.0f + (i % 8) * 0.85f, -3.0f + (i / 8) * 0.85f, 0.0f);
        c.Radius = 0.25f;
        c.Color = TEVector4(0.95f, 0.55f, 0.20f, 1.0f);
        c.EntityID = i;
        circles.Add(c);
    }

    fb->Bind();
    RenderCommand::SetViewport(0, 0, spec.Width, spec.Height);
    RenderCommand::SetClearColor(TEVector4(0.05f, 0.05f, 0.08f, 1.0f));
    RenderCommand::Clear();
    renderer->BeginFrame(camera.GetViewProjectionMatrix());
    renderer->DrawInstancedCircles(circles);
    renderer->EndFrame();
    const auto circleStats = renderer->GetStats();
    fb->Unbind();

    TE_CHECK_EQ(circleStats.CircleCount, 64u);
    TE_CHECK_EQ(circleStats.InstancedDrawCalls, 1u);

    TEArray<uint8> circlePixels;
    TE_CHECK(fb->ReadPixels(0, circlePixels));
    uint32 nonBgPixels = 0;
    for (size_t i = 0; i + 3 < circlePixels.Num(); i += 4)
    {
        if (circlePixels[i] > 60)
            nonBgPixels++;
    }
    TE_CHECK(nonBgPixels > 500u);

    renderer->SetInstanceMode(InstanceMode::Auto);
}

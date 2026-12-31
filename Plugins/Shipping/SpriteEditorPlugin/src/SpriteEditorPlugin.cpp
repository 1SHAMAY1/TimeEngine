#include "SpriteEditorPlugin.hpp"
#include "AssetManager.hpp"
#include "CLI/CLIRegistry.hpp"
#include "CLI/SpriteCLICommand.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "SpriteMode.hpp"
#include "Submodes/PixelPaintSubmode.hpp"
#include "Submodes/SpriteTScriptHost.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

void SpriteEditorPlugin::OnLoad()
{
    TE_CORE_INFO("[SpriteEditorPlugin] Loaded successfully.");
    auto mode = CreateRef<SpriteMode>();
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
    desc.EnumerateSubModesFn = [mode]() -> TEArray<TEString>
    {
        TEArray<TEString> out;
        for (size_t i = 0; i < mode->m_Submodes.Num(); ++i)
        {
            if (mode->m_Submodes[i])
                out.Add(mode->m_Submodes[i]->GetName());
        }
        return out;
    };
    desc.SetSubModeFn = [mode](const TEString &subMode) -> bool
    {
        for (size_t i = 0; i < mode->m_Submodes.Num(); ++i)
        {
            if (mode->m_Submodes[i] && mode->m_Submodes[i]->GetName().Equals(subMode, ESearchCase::IgnoreCase))
            {
                mode->SwitchSubmode(static_cast<int>(i));
                return true;
            }
        }
        return false;
    };
    EditorWorld::RegisterMode(desc);

    EditorModalComponent exportModal;
    exportModal.ModalId = "sprite_export";
    exportModal.Title = "Sprite Export Suite";
    exportModal.Priority = 200;
    exportModal.IsOpenFn = [mode]() { return mode->m_ExportLayer && mode->m_ExportLayer->IsOpen(); };
    exportModal.DrawFn = [mode]()
    {
        if (mode->m_ExportLayer && mode->m_ExportLayer->IsOpen())
            mode->m_ExportLayer->OnTimeGUIRender();
    };
    exportModal.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> subs;
        subs.Add("single_frame");
        subs.Add("spritesheet");
        return subs;
    };
    exportModal.OpenForCaptureFn = [mode](const TEString &subState)
    {
        if (mode->m_ExportLayer)
        {
            mode->m_ExportLayer->Open(mode.get());
            mode->m_ExportLayer->SetActiveTab(subState.Equals("spritesheet", ESearchCase::IgnoreCase)
                                                  ? SpriteExportTab::Spritesheet
                                                  : SpriteExportTab::SingleFrame);
        }
    };
    exportModal.CloseForCaptureFn = [mode]()
    {
        if (mode->m_ExportLayer)
            mode->m_ExportLayer->Close();
    };
    EditorWorld::RegisterModal(exportModal);

    EditorModalComponent resizeModal;
    resizeModal.ModalId = "resize_canvas";
    resizeModal.Title = "Resize Canvas";
    resizeModal.Priority = 210;
    resizeModal.IsOpenFn = [mode]() { return mode->m_PixelPaintSubmode && mode->m_PixelPaintSubmode->IsResizeModalOpen(); };
    resizeModal.DrawFn = [mode]()
    {
        if (mode->m_PixelPaintSubmode && mode->m_PixelPaintSubmode->IsResizeModalOpen())
            mode->m_PixelPaintSubmode->DrawResizeModal(mode.get());
    };
    resizeModal.OpenForCaptureFn = [mode](const TEString &)
    {
        if (mode->m_PixelPaintSubmode)
            mode->m_PixelPaintSubmode->OpenResizeModal(mode.get());
    };
    resizeModal.CloseForCaptureFn = [mode]()
    {
        if (mode->m_PixelPaintSubmode)
            mode->m_PixelPaintSubmode->CloseResizeModal();
    };
    EditorWorld::RegisterModal(resizeModal);

    CLIRegistry::Get().RegisterCommand(BuildSpriteCLICommand());
}

void SpriteEditorPlugin::OnUnload()
{
    TE_CORE_INFO("[SpriteEditorPlugin] Unloading...");
    CLIRegistry::Get().UnregisterCommand("sprite");
    EditorWorld::UnregisterModal("resize_canvas");
    EditorWorld::UnregisterModal("sprite_export");
    EditorWorld::UnregisterMode("Sprite Mode");
}

void SpriteEditorPlugin::RegisterTests()
{
    TestRegistry::RegisterTest("SpriteEditor", "GridSlicingUVMath", false,
                               [](TestContext &ctx)
                               {
                                   // Test slicing a 64x64 texture into 16x16 tiles (4x4 grid = 16 frames)
                                   uint32_t texW = 64;
                                   uint32_t texH = 64;
                                   uint32_t frameW = 16;
                                   uint32_t frameH = 16;

                                   uint32_t cols = texW / frameW;
                                   uint32_t rows = texH / frameH;
                                   TE_CHECK_EQ(cols, 4);
                                   TE_CHECK_EQ(rows, 4);
                                   TE_CHECK_EQ(cols * rows, 16);

                                   // Frame index 5 = row 1, col 1
                                   uint32_t frameIdx = 5;
                                   uint32_t r = frameIdx / cols;
                                   uint32_t c = frameIdx % cols;
                                   TE_CHECK_EQ(r, 1);
                                   TE_CHECK_EQ(c, 1);

                                   float uMin = static_cast<float>(c * frameW) / static_cast<float>(texW);
                                   float vMin = static_cast<float>(r * frameH) / static_cast<float>(texH);
                                   float uMax = static_cast<float>((c + 1) * frameW) / static_cast<float>(texW);
                                   float vMax = static_cast<float>((r + 1) * frameH) / static_cast<float>(texH);

                                   TE_CHECK_EQ(uMin, 0.25f);
                                   TE_CHECK_EQ(vMin, 0.25f);
                                   TE_CHECK_EQ(uMax, 0.50f);
                                   TE_CHECK_EQ(vMax, 0.50f);
                               });
}

void SpriteEditorPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    TEColor bgCol = TEColor::FromRGBA8(30, 20, 44, 255);
    TEColor borderCol = TEColor::FromRGBA8(107, 107, 255, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    // 4x4 pixel art canvas grid
    float gridX = min.x + 10.0f;
    float gridY = min.y + 8.0f;
    float cell = 6.5f;

    // Pixel heart bitmap pattern (4x4)
    unsigned int heartMap[4][4] = {{0x00000000, 0xFFFF4757, 0xFFFF4757, 0x00000000},
                                   {0xFFFF4757, 0xFFFF6B81, 0xFFFF4757, 0xFFFF4757},
                                   {0xFFFF4757, 0xFFFF4757, 0xFFFF6B81, 0xFFFF4757},
                                   {0x00000000, 0xFFFF4757, 0x00000000, 0x00000000}};

    for (int r = 0; r < 4; ++r)
    {
        for (int col = 0; col < 4; ++col)
        {
            TEVector2 cMin(gridX + col * cell, gridY + r * cell);
            TEVector2 cMax(cMin.x + cell - 1.0f, cMin.y + cell - 1.0f);
            unsigned int colVal = heartMap[r][col] ? heartMap[r][col] : 0xFF3D1E28;
            TEColor cellCol = TEColor::FromRGBA8(TECast<uint8_t>(colVal & 0xFFu),
                                                 TECast<uint8_t>((colVal >> 8) & 0xFFu),
                                                 TECast<uint8_t>((colVal >> 16) & 0xFFu),
                                                 TECast<uint8_t>((colVal >> 24) & 0xFFu));
            dl.AddRectFilled(cMin, cMax, cellCol, 1.0f);
        }
    }

    // Crosshair cursor
    TEVector2 cur(gridX + 1.0f * cell + cell * 0.5f, gridY + 1.0f * cell + cell * 0.5f);
    dl.AddRect(TEVector2(cur.x - 4.0f, cur.y - 4.0f), TEVector2(cur.x + 4.0f, cur.y + 4.0f), TEColor::FromRGBA8(255, 255, 255, 255), 0.0f, 1.2f);

    // Mini palette swatches at bottom
    dl.AddRectFilled(TEVector2(min.x + 10.0f, max.y - 9.0f), TEVector2(min.x + 17.0f, max.y - 4.0f), TEColor::FromRGBA8(87, 71, 255, 255), 1.5f);
    dl.AddRectFilled(TEVector2(min.x + 20.0f, max.y - 9.0f), TEVector2(min.x + 27.0f, max.y - 4.0f), TEColor::FromRGBA8(115, 213, 46, 255), 1.5f);
    dl.AddRectFilled(TEVector2(min.x + 30.0f, max.y - 9.0f), TEVector2(min.x + 37.0f, max.y - 4.0f), TEColor::FromRGBA8(255, 144, 30, 255), 1.5f);
}

TE_DEFINE_PLUGIN(SpriteEditorPlugin);

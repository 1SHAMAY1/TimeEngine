#include "SpriteEditorPlugin.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "EditorMode.hpp"
#include "SpriteMode.hpp"
#include "Submodes/SpriteTScriptHost.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

void SpriteEditorPlugin::OnLoad()
{
    TE_CORE_INFO("[SpriteEditorPlugin] Loaded successfully.");
    EditorModeRegistry::RegisterMode<SpriteMode>();
}

void SpriteEditorPlugin::OnUnload()
{
    TE_CORE_INFO("[SpriteEditorPlugin] Unloading...");
    EditorModeRegistry::UnregisterMode("Sprite Mode");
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
    unsigned int bgCol = 0xFF2C141E;
    unsigned int borderCol = 0xFFFF6B6B;
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 0, 1.0f);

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
            dl.AddRectFilled(cMin, cMax, colVal, 1.0f);
        }
    }

    // Crosshair cursor
    TEVector2 cur(gridX + 1.0f * cell + cell * 0.5f, gridY + 1.0f * cell + cell * 0.5f);
    dl.AddRect(TEVector2(cur.x - 4.0f, cur.y - 4.0f), TEVector2(cur.x + 4.0f, cur.y + 4.0f), 0xFFFFFFFF, 0.0f, 0, 1.2f);

    // Mini palette swatches at bottom
    dl.AddRectFilled(TEVector2(min.x + 10.0f, max.y - 9.0f), TEVector2(min.x + 17.0f, max.y - 4.0f), 0xFFFF4757, 1.5f);
    dl.AddRectFilled(TEVector2(min.x + 20.0f, max.y - 9.0f), TEVector2(min.x + 27.0f, max.y - 4.0f), 0xFF2ED573, 1.5f);
    dl.AddRectFilled(TEVector2(min.x + 30.0f, max.y - 9.0f), TEVector2(min.x + 37.0f, max.y - 4.0f), 0xFF1E90FF, 1.5f);
}

TE_REGISTER_PLUGIN(SpriteEditorPlugin);

#ifdef TE_PLATFORM_WINDOWS
#define TE_SPRITE_CLI_EXPORT __declspec(dllexport)
#else
#define TE_SPRITE_CLI_EXPORT __attribute__((visibility("default")))
#endif

extern "C" TE_SPRITE_CLI_EXPORT int TE_SpritePlugin_RunCLI(int argc, const char **argv)
{
    if (argc < 1)
    {
        printf("ok=false\nerror=Missing sprite action (list-templates | run-tscript | export-template)\n");
        return 2;
    }

    const TEString action(argv[0]);
    if (action == "list-templates")
    {
        const TEArray<SpriteTScriptTemplateEntry> templates = SpriteTScriptHost::DiscoverTemplates();
        for (size_t i = 0; i < templates.Num(); ++i)
            printf("%s\n", templates[i].Id.c_str());
        return 0;
    }

    if (action == "run-tscript" || action == "export-template")
    {
        TEString inPath;
        TEString templateId;
        TEString outPath;
        bool fullSheet = false;
        int32 frameIdx = 0;
        int32 overrideCols = 0;
        int32 overrideRows = 0;
        TEArray<TEString> varOverrides;

        for (int i = 1; i < argc; ++i)
        {
            const TEString arg(argv[i]);
            if (arg == "--in" && i + 1 < argc) inPath = argv[++i];
            else if (arg == "--id" && i + 1 < argc) templateId = argv[++i];
            else if (arg == "--out" && i + 1 < argc) outPath = argv[++i];
            else if (arg == "--sheet") fullSheet = true;
            else if (arg == "--frame" && i + 1 < argc) frameIdx = TEString(argv[++i]).ToInt();
            else if (arg == "--cols" && i + 1 < argc) overrideCols = TEString(argv[++i]).ToInt();
            else if (arg == "--rows" && i + 1 < argc) overrideRows = TEString(argv[++i]).ToInt();
            else if (arg == "--var" && i + 1 < argc) varOverrides.Add(TEString(argv[++i]));
        }

        if (action == "export-template")
        {
            const TEArray<SpriteTScriptTemplateEntry> templates = SpriteTScriptHost::DiscoverTemplates();
            for (size_t i = 0; i < templates.Num(); ++i)
            {
                if (templates[i].Id == templateId)
                {
                    inPath = templates[i].FilePath;
                    break;
                }
            }
        }

        if (inPath.IsEmpty() || !TEFileSystem::Exists(inPath))
        {
            printf("ok=false\nerror=Input script or template not found\n");
            return 3;
        }
        if (outPath.IsEmpty())
        {
            printf("ok=false\nerror=Missing --out <png_path>\n");
            return 2;
        }

        TEString src = TEFileSystem::ReadAllText(inPath);
        SpriteTScriptHost host;
        if (!host.Compile(src, inPath))
        {
            const auto &errs = host.GetErrors();
            printf("ok=false\nerror=%s\n", errs.IsEmpty() ? "Compile failed" : errs[0].c_str());
            return 4;
        }

        auto ApplyNumOverride = [&](const TEString &k, double numVal)
        {
            SpriteTScriptVariable v;
            v.Name = k;
            v.TypeName = "float";
            v.Value = TScriptValue::Number(numVal);
            host.AddOrUpdateVariable(v);
        };
        if (overrideCols > 0) ApplyNumOverride("cols", TECast<double>(overrideCols));
        if (overrideRows > 0) ApplyNumOverride("rows", TECast<double>(overrideRows));

        for (size_t i = 0; i < varOverrides.Num(); ++i)
        {
            const int32 eq = TECast<int32>(varOverrides[i].Find("="));
            if (eq > 0)
            {
                TEString k = varOverrides[i].Left(TECast<size_t>(eq));
                TEString valStr = varOverrides[i].Substr(TECast<size_t>(eq + 1));
                ApplyNumOverride(k, TECast<double>(valStr.ToFloat()));
            }
        }

        if (!host.EvaluateFrame(frameIdx, 0.0f, fullSheet))
        {
            const auto &errs = host.GetErrors();
            printf("ok=false\nerror=%s\n", errs.IsEmpty() ? "Evaluation failed" : errs[0].c_str());
            return 1;
        }

        TEArray<uint8> packed;
        SpriteEditorUtils::PackRGBA8(host.GetPixelBuffer(), packed);
        AssetManager::ExportImagePNG(outPath, host.GetBufferWidth(), host.GetBufferHeight(), 4, packed.Data());

        const SpriteNineSliceMargins ns = host.GetNineSlice();
        printf("ok=true\nwidth=%d\nheight=%d\nframes=%d\nnine_slice=%d,%d,%d,%d\noutput=%s\n",
               host.GetBufferWidth(), host.GetBufferHeight(), host.GetTotalFrames(),
               ns.Left, ns.Right, ns.Top, ns.Bottom, outPath.c_str());
        return 0;
    }

    printf("ok=false\nerror=Unknown sprite action: %s\n", action.c_str());
    return 2;
}

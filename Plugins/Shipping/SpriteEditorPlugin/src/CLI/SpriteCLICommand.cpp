#include "CLI/SpriteCLICommand.hpp"
#include "AssetManager.hpp"
#include "SpriteEditorUtils.hpp"
#include "Submodes/SpriteTScriptHost.hpp"
#include "Utils/TEFileSystem.hpp"

static int32 ExecuteSpriteCLICommand(const CLIParsedArgs &args)
{
    if (args.Positionals.IsEmpty())
    {
        printf("ok=false\nerror=Missing sprite action (list-templates | run-tscript | export-template)\n");
        return 2;
    }

    const TEString action = args.Positionals[0];
    if (action == "list-templates")
    {
        const TEArray<SpriteTScriptTemplateEntry> templates = SpriteTScriptHost::DiscoverTemplates();
        for (size_t i = 0; i < templates.Num(); ++i)
            printf("%s\n", templates[i].Id.c_str());
        return 0;
    }

    if (action == "run-tscript" || action == "export-template")
    {
        TEString inPath = args.GetString("in");
        TEString templateId = args.GetString("id");
        TEString outPath = args.GetString("out");
        bool fullSheet = args.GetBool("sheet", false);
        int32 frameIdx = args.GetInt("frame", 0);
        int32 overrideCols = args.GetInt("cols", 0);
        int32 overrideRows = args.GetInt("rows", 0);
        TEArray<TEString> varOverrides = args.GetList("var");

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
        if (overrideCols > 0)
            ApplyNumOverride("cols", TECast<double>(overrideCols));
        if (overrideRows > 0)
            ApplyNumOverride("rows", TECast<double>(overrideRows));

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

CLICommandDescriptor BuildSpriteCLICommand()
{
    CLICommandDescriptor desc;
    desc.Name = "sprite";
    desc.Category = "Plugins";
    desc.Summary = "Headless SpriteEditor TScript runner and template exporter";
    desc.TargetMask = TECast<uint32>(ECLITargetApp::CLI);
    desc.Flags.Add({"in", "", "Input TScript .teasset path", "", ECLIFlagType::String});
    desc.Flags.Add({"id", "", "Template ID for export-template", "", ECLIFlagType::String});
    desc.Flags.Add({"out", "", "Output PNG path", "", ECLIFlagType::String});
    desc.Flags.Add({"sheet", "", "Export full spritesheet/tilemap", "", ECLIFlagType::Bool});
    desc.Flags.Add({"frame", "", "Frame index to evaluate", "0", ECLIFlagType::Int});
    desc.Flags.Add({"cols", "", "Override spritesheet columns", "0", ECLIFlagType::Int});
    desc.Flags.Add({"rows", "", "Override spritesheet rows", "0", ECLIFlagType::Int});
    desc.Flags.Add({"var", "", "Override variable (key=value)", "", ECLIFlagType::StringList,
                    TECast<uint32>(ECLITargetApp::CLI), true});
    desc.ExecuteFn = ExecuteSpriteCLICommand;
    return desc;
}

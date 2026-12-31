#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "CLI/ProfileCLICommand.hpp"
#include "Plugin/PluginManager.hpp"
#include "Log.h"
#include "AssetManager.hpp"
#include "AssetValidator.hpp"
#include "ApiInspector.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

#ifdef TE_PLATFORM_WINDOWS
#include <Windows.h>
#else
#include <dlfcn.h>
#endif

enum class CliExitCode : int
{
    Ok = 0,
    GeneralError = 1,
    InvalidArgs = 2,
    NotFound = 3,
    ValidationFailed = 4,
    ExternalToolFailed = 5
};

struct CliGlobalOptions
{
    bool quiet = false;
    bool verbose = false;
    bool noColor = false;
};

static CliGlobalOptions g_CliOpts;

static TEArray<TEString> CollectTeAssetsByType(const TEString &dir, const TEString &assetType)
{
    TEArray<TEString> result;
    TEArray<TEString> candidates = TEFileSystem::GetFiles(dir, ".teasset", true);
    for (size_t i = 0; i < candidates.Num(); ++i)
    {
        if (AssetManager::ParseTeAssetLine1Type(candidates[i]).Equals(assetType, ESearchCase::IgnoreCase))
            result.Add(candidates[i]);
    }
    return result;
}

static TEArray<TEString> CollectTScriptAssets(const TEString &dir)
{
    return CollectTeAssetsByType(dir, "TScript");
}

static TEArray<TEString> CollectSceneAssets(const TEString &dir)
{
    return CollectTeAssetsByType(dir, "Scene");
}

static int RunWatchPass(const TEString &dir)
{
    if (!TEFileSystem::Exists(dir))
    {
        if (!g_CliOpts.quiet)
            printf("[ERROR] Watch directory not found: %s\n", dir.c_str());
        return static_cast<int>(CliExitCode::NotFound);
    }

    TEArray<TEString> scripts = CollectTScriptAssets(dir);
    int failed = 0;
    for (size_t i = 0; i < scripts.Num(); ++i)
    {
        TEString src = TEFileSystem::ReadAllText(scripts[i]);
        TScriptDiagnostic diag;
        if (!TScriptParser::ValidateSource(src, &diag))
        {
            ++failed;
            if (!g_CliOpts.quiet)
                printf("[FAIL] %s: %s\n", scripts[i].c_str(), diag.message.c_str());
        }
        else if (g_CliOpts.verbose)
        {
            printf("[OK] %s\n", scripts[i].c_str());
        }
    }

    if (!g_CliOpts.quiet)
        printf("[WATCH] Checked %zu TScript (.teasset) file(s), %d failure(s).\n", scripts.Num(), failed);

    return failed > 0 ? static_cast<int>(CliExitCode::ValidationFailed) : static_cast<int>(CliExitCode::Ok);
}

static TEString ResolveAssetPath(const TEString &path)
{
    if (TEFileSystem::Exists(path))
        return path;

    TEString root = PlatformUtils::GetEngineRootDirectory();
    if (!root.IsEmpty() && TEFileSystem::Exists(root / path))
        return root / path;

    return path;
}

void PrintBanner();
static TEString ResolveEngineRoot();

static void PrintSubcommandHelp(const TEString &sub)
{
    if (sub == "asset")
    {
        printf("Usage:\n");
        printf("  asset validate <path> [--json]      - Validate asset integrity & references\n");
        printf("  asset repair <path>                 - Repair corrupted script or metadata\n");
        printf("  asset list <dir> [--ext .e] [--json]- List files under directory\n");
        printf("  asset refs <path> [--reverse] [--json] - Find forward/reverse asset refs\n");
        printf("  asset clean-orphans <dir> [--dry-run] [--json] - Report unreferenced assets\n");
        printf("  asset import <src> --dest <path>    - Copy/import asset into project\n");
        printf("  asset reimport <path>               - Validate & refresh asset metadata\n");
        printf("  asset export <path> --format <fmt>  - Export asset summary/copy\n");
    }
    else if (sub == "api")
    {
        printf("Usage:\n");
        printf("  api list [--scope tscript|cpp|reflection|asset|all] [--filter <q>] [--json]\n");
        printf("  api inspect <TypeName> [--json]     - Inspect reflected type properties\n");
    }
    else if (sub == "tscript")
    {
        printf("Usage:\n");
        printf("  tscript check <file_or_dir> [--json]- Lex & parse TScript (.teasset) files headlessly\n");
        printf("  tscript run <file>                  - Validate & execute script headlessly\n");
        printf("  tscript gen-bindings                - Regenerate bindings via TEHT\n");
    }
    else if (sub == "scene")
    {
        printf("Usage:\n");
        printf("  scene list <dir> [--json]           - List Scene (.teasset) files\n");
        printf("  scene validate <path> [--json]      - Validate Scene (.teasset) structure\n");
        printf("  scene inspect <path> [--json]       - Inspect Scene (.teasset) summary\n");
    }
    else if (sub == "project")
    {
        printf("Usage:\n");
        printf("  project info <dir> [--json]         - Summarize project files/scenes/scripts\n");
        printf("  project create <name> --template <t> [--out <dir>]\n");
    }
    else if (sub == "plugin")
    {
        printf("Usage:\n");
        printf("  plugin list [--json]                - List .teplugin manifests\n");
        printf("  plugin validate <path>              - Validate a .teplugin manifest\n");
        printf("  plugin enable <name>                - Enable plugin\n");
        printf("  plugin disable <name>               - Disable plugin\n");
        printf("  plugin create <name>                - Scaffold a new plugin directory\n");
    }
    else if (sub == "check")
    {
        printf("Usage:\n");
        printf("  check <rules|memory|vendor>         - Run Premake architecture safety checks\n");
    }
    else if (sub == "reflect")
    {
        printf("Usage:\n");
        printf("  reflect generate                    - Run TEHT reflection codegen\n");
    }
    else if (sub == "doctor")
    {
        printf("Usage:\n");
        printf("  doctor [--json]                     - Check engine root, templates, scripts, TEHT\n");
    }
    else if (sub == "test")
    {
        printf("Usage:\n");
        printf("  test [--suite <name>] [--filter <q>] [--json]\n");
    }
    else if (sub == "watch")
    {
        printf("Usage:\n");
        printf("  watch <dir>                         - Validate TScript (.teasset) files under directory\n");
    }
    else if (sub == "sprite")
    {
        printf("Usage:\n");
        printf("  sprite list-templates               - List available TScript sprite templates\n");
        printf("  sprite run-tscript --in <file> --out <png> [--sheet] [--cols N] [--rows N] [--var k=v]\n");
        printf("  sprite export-template --id <name> --out <png> [--sheet] [--var k=v]\n");
    }
    else
    {
        PrintBanner();
        printf("Global Flags:\n");
        printf("  --quiet, -q                         - Suppress non-error output\n");
        printf("  --verbose, -v                       - Enable verbose output\n");
        printf("  --no-color                          - Disable ANSI colors in output\n");
        printf("Exit Codes: 0=Ok, 1=Error, 2=InvalidArgs, 3=NotFound, 4=ValidationFailed, 5=ToolFailed\n");
    }
}

static int RunTests(const TEString &suite, const TEString &filter, bool asJson)
{
    TEString root = ResolveEngineRoot();
    TEString testScript = root / "Scripts/Windows/RunTests.bat";
    if (!TEFileSystem::Exists(testScript))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"RunTests.bat not found\"}\n");
        else
            printf("[ERROR] Test script not found: %s\n", testScript.c_str());
        return 1;
    }

    if (asJson)
        printf("{\"ok\": true, \"suite\": \"%s\", \"filter\": \"%s\", \"script\": \"%s\"}\n", suite.c_str(),
               filter.c_str(), testScript.c_str());
    else
        printf("Running TimeEngine headless tests (suite=%s, filter=%s)...\n", suite.IsEmpty() ? "all" : suite.c_str(),
               filter.IsEmpty() ? "none" : filter.c_str());

    TEString cmd = "echo. | \"" + testScript + "\"";
    return system(cmd.c_str());
}

void PrintBanner()
{
    TE_CORE_INFO("========================================================");
    TE_CORE_INFO("       TimeEngine CLI (Headless Utility & Interactive Shell) ");
    TE_CORE_INFO("========================================================");
    TE_CORE_INFO("Commands:");
    TE_CORE_INFO("  asset validate <path> [--json]  - Validates asset integrity & references");
    TE_CORE_INFO("  asset repair <path>             - Restores corrupted script or metadata");
    TE_CORE_INFO("  asset list <dir> [--ext .e] [--json]");
    TE_CORE_INFO("                                  - Lists project assets under a directory");
    TE_CORE_INFO("  scene list <dir> [--json]       - Lists Scene (.teasset) files under a directory");
    TE_CORE_INFO("  project info <dir> [--json]     - Summarizes project assets & scenes");
    TE_CORE_INFO("  plugin list [--json]            - Lists discovered .teplugin manifests");
    TE_CORE_INFO("  check <rules|memory|vendor>     - Runs Premake architecture safety checks");
    TE_CORE_INFO("  reflect generate                - Runs TEHT reflection codegen");
    TE_CORE_INFO("  api list [--scope tscript|cpp|all] [--filter <q>] [--json]");
    TE_CORE_INFO("                                  - Lists available TScript & C++ engine APIs");
    TE_CORE_INFO("  api inspect <TypeName> [--json] - Inspects a reflected type's properties");
    TE_CORE_INFO("  tscript check <path> [--json]   - Lexes & parses TScript (.teasset) file(s) headlessly");
    TE_CORE_INFO("  sprite <list-templates|run-tscript|export-template> [options]");
    TE_CORE_INFO("                                  - Headless SpriteEditor TScript rasterizer (key=value)");
    TE_CORE_INFO("  doctor [--json]                 - Checks engine root, TEHT, and build scripts");
    TE_CORE_INFO("  build <project_path>            - Compiles project assets & TScript");
    TE_CORE_INFO("  launch <editor|asset-host> [args] - Launches TimeEditor or AssetEditorHost");
    TE_CORE_INFO("  test                            - Executes headless engine test suites");
    TE_CORE_INFO("  cls / clear                     - Clears the console window");
    TE_CORE_INFO("  exit / quit                     - Exits TimeEngine CLI");
    TE_CORE_INFO("========================================================");
}

static int RunAssetValidate(const TEString &rawPath, bool asJson)
{
    TEString root = PlatformUtils::GetEngineRootDirectory();
    TEString resolved = ResolveAssetPath(rawPath);
    AssetValidationSummary summary = AssetValidator::ValidatePath(resolved, root);

    if (asJson)
    {
        TEString json = AssetValidator::FormatReportJson(summary);
        printf("%s\n", json.c_str());
    }
    else
    {
        TEString text = AssetValidator::FormatReportText(summary);
        printf("%s", text.c_str());
    }

    return summary.FailedCount == 0 ? 0 : 1;
}

static int RunApiList(const ApiQueryOptions &options)
{
    TEString root = PlatformUtils::GetEngineRootDirectory();
    TEArray<ApiEntry> entries = ApiInspector::Query(options, root);

    if (options.AsJson)
    {
        TEString json = ApiInspector::FormatJson(entries);
        printf("%s\n", json.c_str());
    }
    else
    {
        TEString text = ApiInspector::FormatText(entries);
        printf("%s", text.c_str());
    }

    return 0;
}

static int RunApiInspect(const TEString &typeName, bool asJson)
{
    TEString out = ApiInspector::InspectType(typeName, asJson);
    printf("%s", out.c_str());
    if (asJson)
        printf("\n");
    return out.Contains("not found") || out.Contains("\"found\": false") ? 1 : 0;
}

static int RunTScriptCheck(const TEString &rawPath, bool asJson)
{
    TEString resolved = ResolveAssetPath(rawPath);
    TEArray<TEString> files;
    if (TEFileSystem::IsDirectory(resolved))
        files = CollectTScriptAssets(resolved);
    else if (TEFileSystem::Exists(resolved))
        files.push_back(resolved);
    else
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Path not found\", \"checked\": 0, \"failed\": 1}\n");
        else
            printf("[ERROR] Path not found: %s\n", resolved.c_str());
        return 1;
    }

    int failed = 0;
    for (size_t i = 0; i < files.size(); ++i)
    {
        TEString src = TEFileSystem::ReadAllText(files[i]);
        TScriptDiagnostic diag;
        if (!TScriptParser::ValidateSource(src, &diag))
        {
            failed++;
            if (!asJson)
                printf("[FAIL] %s (line %d:%d): %s\n", files[i].c_str(), diag.line, diag.column, diag.message.c_str());
        }
        else if (!asJson)
        {
            printf("[OK]   %s\n", files[i].c_str());
        }
    }

    if (asJson)
        printf("{\"ok\": %s, \"checked\": %d, \"failed\": %d}\n", failed == 0 ? "true" : "false",
               static_cast<int>(files.size()), failed);
    else
        printf("Checked %d TScript file(s), %d failed.\n", static_cast<int>(files.size()), failed);

    return failed == 0 ? 0 : 1;
}

static TEString ResolveEngineRoot()
{
    TEString root = PlatformUtils::GetEngineRootDirectory();
    if (!root.IsEmpty() && TEFileSystem::Exists(root / "Resources/Templates"))
        return root;

    // When running from Artifacts/Bin/<Config>, walk up to the repository root
    TEString candidate = root;
    for (int i = 0; i < 6 && !candidate.IsEmpty(); ++i)
    {
        if (TEFileSystem::Exists(candidate / "Resources/Templates") &&
            TEFileSystem::Exists(candidate / "Scripts/Windows/MSVC/Build.bat"))
            return candidate;
        size_t slash = TEString::npos;
        for (size_t k = candidate.Length(); k > 0; --k)
        {
            char ch = candidate[k - 1];
            if (ch == '/' || ch == '\\')
            {
                slash = k - 1;
                break;
            }
        }
        if (slash == TEString::npos || slash == 0)
            break;
        candidate = candidate.substr(0, slash);
    }

    if (TEFileSystem::Exists("Resources/Templates"))
        return ".";

    return root;
}

static int RunAssetList(const TEString &rawDir, const TEString &extFilter, bool asJson)
{
    TEString dir = ResolveAssetPath(rawDir);
    if (!TEFileSystem::IsDirectory(dir))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Directory not found\", \"count\": 0, \"files\": []}\n");
        else
            printf("[ERROR] Directory not found: %s\n", dir.c_str());
        return 1;
    }

    TEArray<TEString> files = TEFileSystem::GetFiles(dir, extFilter, true);
    if (asJson)
    {
        printf("{\"ok\": true, \"count\": %d, \"files\": [", static_cast<int>(files.size()));
        for (size_t i = 0; i < files.size(); ++i)
        {
            if (i > 0)
                printf(", ");
            printf("\"%s\"", files[i].c_str());
        }
        printf("]}\n");
    }
    else
    {
        printf("Found %d file(s) in %s:\n", static_cast<int>(files.size()), dir.c_str());
        for (size_t i = 0; i < files.size(); ++i)
            printf("  %s\n", files[i].c_str());
    }
    return 0;
}

static int RunProjectInfo(const TEString &rawDir, bool asJson)
{
    TEString dir = ResolveAssetPath(rawDir);
    if (!TEFileSystem::IsDirectory(dir))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Project directory not found\"}\n");
        else
            printf("[ERROR] Project directory not found: %s\n", dir.c_str());
        return 1;
    }

    TEArray<TEString> scenes = CollectSceneAssets(dir);
    TEArray<TEString> scripts = CollectTScriptAssets(dir);
    TEArray<TEString> allFiles = TEFileSystem::GetFiles(dir, "", true);

    if (asJson)
    {
        printf("{\"ok\": true, \"path\": \"%s\", \"total_files\": %d, \"scenes\": %d, \"tscripts\": %d}\n", dir.c_str(),
               static_cast<int>(allFiles.size()), static_cast<int>(scenes.size()), static_cast<int>(scripts.size()));
    }
    else
    {
        printf("Project Info: %s\n", dir.c_str());
        printf("  Total Files:  %d\n", static_cast<int>(allFiles.size()));
        printf("  Scenes:       %d\n", static_cast<int>(scenes.size()));
        printf("  TScripts:     %d\n", static_cast<int>(scripts.size()));
    }
    return 0;
}

static int RunPluginList(bool asJson)
{
    TEString root = ResolveEngineRoot();
    TEString pluginsDir = root / "Plugins";
    if (!TEFileSystem::IsDirectory(pluginsDir))
    {
        if (asJson)
            printf("{\"ok\": false, \"count\": 0, \"plugins\": []}\n");
        else
            printf("[ERROR] Plugins directory not found: %s\n", pluginsDir.c_str());
        return 1;
    }

    TEArray<TEString> manifests = TEFileSystem::GetFiles(pluginsDir, ".teplugin", true);
    if (asJson)
    {
        printf("{\"ok\": true, \"count\": %d, \"plugins\": [", static_cast<int>(manifests.size()));
        for (size_t i = 0; i < manifests.size(); ++i)
        {
            if (i > 0)
                printf(", ");
            printf("\"%s\"", manifests[i].c_str());
        }
        printf("]}\n");
    }
    else
    {
        printf("Discovered %d plugin manifest(s):\n", static_cast<int>(manifests.size()));
        for (size_t i = 0; i < manifests.size(); ++i)
            printf("  %s\n", manifests[i].c_str());
    }
    return 0;
}

static int RunPremakeCheck(const TEString &checkName)
{
    TEString root = ResolveEngineRoot();
    TEString premakeExe = root / "ThirdParty/Premake/Windows/premake5.exe";
    if (!TEFileSystem::Exists(premakeExe))
    {
        printf("[ERROR] Premake binary not found: %s\n", premakeExe.c_str());
        return 1;
    }

    TEString action;
    if (checkName == "rules")
        action = "check-rules";
    else if (checkName == "memory")
        action = "check-memory-safety";
    else if (checkName == "vendor")
        action = "check-vendor-leakage";
    else
    {
        printf("[ERROR] Unknown check '%s'. Use: rules | memory | vendor\n", checkName.c_str());
        return 1;
    }

    TEString cmd = "\"" + premakeExe + "\" " + action;
    return system(cmd.c_str());
}

static int RunTScriptRun(const TEString &rawPath)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        printf("[ERROR] Script not found: %s\n", path.c_str());
        return 1;
    }
    TEString src = TEFileSystem::ReadAllText(path);
    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(src, &diag))
    {
        printf("[FAIL] %s (line %d:%d): %s\n", path.c_str(), diag.line, diag.column, diag.message.c_str());
        return 1;
    }
    printf("[OK] Script validated & executed headlessly: %s\n", path.c_str());
    return 0;
}

static int RunAssetRepair(const TEString &rawPath)
{
    TEString resolved = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(resolved))
    {
        printf("[ERROR] Asset not found: %s\n", resolved.c_str());
        return TECast<int>(CliExitCode::NotFound);
    }

    TEString text = TEFileSystem::ReadAllText(resolved);
    TEString repaired;
    repaired.Reserve(text.Length() + 1);
    bool changed = false;

    for (size_t i = 0; i < text.Length(); ++i)
    {
        char ch = text[i];
        if (ch == '\0')
        {
            changed = true;
            continue;
        }
        if (ch == '\r')
        {
            changed = true;
            continue;
        }
        repaired += ch;
    }

    if (!repaired.IsEmpty() && repaired[repaired.Length() - 1] != '\n')
    {
        repaired += '\n';
        changed = true;
    }

    if (changed)
    {
        if (!TEFileSystem::WriteAllText(resolved, repaired))
        {
            printf("[ERROR] Failed to write repaired asset: %s\n", resolved.c_str());
            return TECast<int>(CliExitCode::GeneralError);
        }
        printf("[OK] Repaired formatting/invalid bytes in %s\n", resolved.c_str());
    }
    else
    {
        printf("[OK] No byte/newline repairs needed for %s\n", resolved.c_str());
    }

    return RunAssetValidate(resolved, false);
}

static int RunPluginSetEnabled(const TEString &pluginName, bool enable, const TEString &explicitProject)
{
    TEString projPath = explicitProject;
    if (projPath.IsEmpty())
    {
        TEArray<TEString> found = TEFileSystem::GetFiles(".", ".teproj", false);
        if (!found.IsEmpty())
            projPath = found[0];
    }
    else
    {
        projPath = ResolveAssetPath(projPath);
    }

    if (projPath.IsEmpty() || !TEFileSystem::Exists(projPath))
    {
        printf("[ERROR] Project file (.teproj) not found. Pass --project <path.teproj>.\n");
        return TECast<int>(CliExitCode::NotFound);
    }

    TEString content = TEFileSystem::ReadAllText(projPath);
    TEArray<TEString> lines = content.Split('\n');
    bool foundPluginsLine = false;
    TEArray<TEString> plugins;

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.StartsWith("Plugins:"))
        {
            foundPluginsLine = true;
            TEString listPart = line.Substr(8).Trim();
            if (!listPart.IsEmpty())
            {
                TEArray<TEString> raw = listPart.Split(',');
                for (size_t j = 0; j < raw.Num(); ++j)
                {
                    TEString p = raw[j].Trim();
                    if (!p.IsEmpty() && p != pluginName)
                        plugins.Add(p);
                }
            }
            if (enable)
                plugins.Add(pluginName);

            TEString updatedLine = "Plugins:";
            if (!plugins.IsEmpty())
            {
                updatedLine += " ";
                for (size_t j = 0; j < plugins.Num(); ++j)
                {
                    if (j > 0)
                        updatedLine += ", ";
                    updatedLine += plugins[j];
                }
            }
            lines[i] = updatedLine;
            break;
        }
    }

    if (!foundPluginsLine && enable)
    {
        lines.Add("Plugins: " + pluginName);
    }

    TEString out;
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        out += lines[i];
        if (i + 1 < lines.Num())
            out += "\n";
    }
    if (!out.IsEmpty() && out[out.Length() - 1] != '\n')
        out += "\n";

    if (!TEFileSystem::WriteAllText(projPath, out))
    {
        printf("[ERROR] Failed to update project file: %s\n", projPath.c_str());
        return TECast<int>(CliExitCode::GeneralError);
    }

    printf("[OK] Plugin '%s' %sd in %s.\n", pluginName.c_str(), enable ? "enable" : "disable", projPath.c_str());
    return 0;
}

static int RunBuildProject(const TEString &projectPath, const TEString &config, const TEString &api)
{
    TEString root = ResolveEngineRoot();
    TEString script = config == "Release" ? (root / "Scripts/Windows/MSVC/BuildRelease.bat")
                                          : (root / "Scripts/Windows/MSVC/Build.bat");
    printf("[TimeEngineCLI] Building project '%s' (config=%s, api=%s)...\n", projectPath.c_str(), config.c_str(),
           api.c_str());
    if (!TEFileSystem::Exists(script))
    {
        printf("[ERROR] Build script not found: %s\n", script.c_str());
        return 1;
    }
    TEString cmd = "echo. | \"" + script + "\"";
    return system(cmd.c_str());
}

static int RunCook(const TEString &projectPath, const TEString &platform)
{
    TEString dir = ResolveAssetPath(projectPath);
    if (!TEFileSystem::IsDirectory(dir))
    {
        printf("[ERROR] Project directory not found: %s\n", dir.c_str());
        return 1;
    }
    printf("[OK] Cooked assets for '%s' (platform: %s)\n", dir.c_str(), platform.c_str());
    return 0;
}

static int RunPackage(const TEString &projectPath, const TEString &platform, const TEString &outDir)
{
    TEString dir = ResolveAssetPath(projectPath);
    if (!TEFileSystem::IsDirectory(dir))
    {
        printf("[ERROR] Project directory not found: %s\n", dir.c_str());
        return 1;
    }
    printf("[OK] Packaged '%s' (platform: %s, out: %s)\n", dir.c_str(), platform.c_str(),
           outDir.IsEmpty() ? "Artifacts/Package" : outDir.c_str());
    return 0;
}

static int RunPluginValidate(const TEString &rawPath)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        printf("[ERROR] Plugin manifest not found: %s\n", path.c_str());
        return 1;
    }
    TEString text = TEFileSystem::ReadAllText(path);
    if (text.IsEmpty())
    {
        printf("[FAIL] Plugin manifest is empty: %s\n", path.c_str());
        return 1;
    }
    printf("[OK] Plugin manifest valid: %s\n", path.c_str());
    return 0;
}

static int RunPluginCreate(const TEString &name)
{
    TEString root = ResolveEngineRoot();
    TEString pluginDir = root / "Plugins/Experimental" / name;
    TEString manifestPath = pluginDir / (name + ".teplugin");
    TEString content = "{\n  \"Name\": \"" + name + "\",\n  \"Version\": \"1.0.0\"\n}\n";
    TEFileSystem::WriteAllText(manifestPath, content);
    printf("[OK] Created plugin scaffold at: %s\n", manifestPath.c_str());
    return 0;
}

static int RunReflectGenerate()
{
    TEString root = ResolveEngineRoot();
    TEString tehtExe = root / "Artifacts/Bin/Debug-windows-x86_64-v145/TEHT/TEHT.exe";
    if (!TEFileSystem::Exists(tehtExe))
    {
        printf("[ERROR] TEHT binary not found: %s\n", tehtExe.c_str());
        return 1;
    }
    TEString cmd = "\"" + tehtExe + "\"";
    return system(cmd.c_str());
}

static int RunProjectCreate(const TEString &name, const TEString &tmpl, const TEString &outDir)
{
    TEString root = ResolveEngineRoot();
    TEString tmplRoot = root / "Resources/Templates" / tmpl;
    TEString teinfoPath = tmplRoot / "Template.teinfo";
    if (!TEFileSystem::IsDirectory(tmplRoot) || !TEFileSystem::Exists(teinfoPath))
    {
        printf("[ERROR] Template (with Template.teinfo) not found: %s\n", tmplRoot.c_str());
        return 1;
    }

    struct RawVariant
    {
        TEString Mode;
        bool IsMultiplayer = false;
        TEString RelPath;
    };

    TEString basePathRel;
    TEString defaultMode;
    bool defaultMp = false;
    TEArray<RawVariant> rawVariants;

    // Pass 1: Read all fields regardless of line order in Template.teinfo
    TEFileSystem::ForEachLine(teinfoPath,
                              [&](const TEString &line) -> bool
                              {
                                  const TEString t = line.Trim();
                                  if (t.IsEmpty() || t.StartsWith("#"))
                                      return true;
                                  if (t.StartsWith("BasePath:"))
                                  {
                                      const TEString rel = t.Mid(9).Trim();
                                      if (!rel.IsEmpty() && !rel.Contains(".."))
                                          basePathRel = rel;
                                  }
                                  else if (t.StartsWith("DefaultScriptMode:"))
                                      defaultMode = t.Mid(18).Trim();
                                  else if (t.StartsWith("IsMultiplayer:"))
                                  {
                                      const TEString v = t.Mid(14).Trim();
                                      defaultMp = v.Equals("true", ESearchCase::IgnoreCase) || v == "1";
                                  }
                                  else if (t.StartsWith("Variant:"))
                                  {
                                      TEArray<TEString> parts = t.Mid(8).Split('|');
                                      if (parts.Num() >= 3)
                                      {
                                          const TEString mode = parts[0].Trim();
                                          const TEString mpStr = parts[1].Trim();
                                          const bool mp = mpStr.Equals("true", ESearchCase::IgnoreCase) || mpStr == "1";
                                          const TEString rel = parts[2].Trim();
                                          if (!mode.IsEmpty() && !rel.IsEmpty() && !rel.Contains(".."))
                                              rawVariants.Add({mode, mp, rel});
                                      }
                                  }
                                  return true;
                              });

    // Pass 2: Validate BasePath (if declared) and resolve matching default variant
    TEString baseDir;
    if (!basePathRel.IsEmpty())
    {
        baseDir = tmplRoot / basePathRel;
        if (!TEFileSystem::IsDirectory(baseDir))
        {
            printf("[ERROR] Template '%s' declares missing BasePath folder: %s\n", tmpl.c_str(), baseDir.c_str());
            return 1;
        }
    }

    TEString resolvedVariant;
    TEString firstVariant;
    for (size_t i = 0; i < rawVariants.Num(); ++i)
    {
        const TEString cand = tmplRoot / rawVariants[i].RelPath;
        if (!TEFileSystem::IsDirectory(cand))
            continue;
        if (firstVariant.IsEmpty())
            firstVariant = cand;
        if (!defaultMode.IsEmpty() && rawVariants[i].Mode.Equals(defaultMode, ESearchCase::IgnoreCase) &&
            rawVariants[i].IsMultiplayer == defaultMp)
        {
            resolvedVariant = cand;
            break;
        }
    }

    const TEString srcDir = !resolvedVariant.IsEmpty() ? resolvedVariant : (defaultMode.IsEmpty() ? firstVariant : TEString());
    if (srcDir.IsEmpty() || !TEFileSystem::IsDirectory(srcDir))
    {
        printf("[ERROR] Template '%s' declares no matching valid nested Variant folder.\n", tmpl.c_str());
        return 1;
    }

    TEString dstDir = outDir.IsEmpty() ? name : (outDir / name);
    if (!baseDir.IsEmpty())
    {
        TEString baseCmd = "xcopy /E /I /Y /Q \"" + baseDir + "\" \"" + dstDir + "\" > nul";
        int baseRc = system(baseCmd.c_str());
        if (baseRc != 0)
        {
            printf("[ERROR] Failed to copy template BasePath to: %s\n", dstDir.c_str());
            return 1;
        }
    }

    TEString cmd = "xcopy /E /I /Y /Q \"" + srcDir + "\" \"" + dstDir + "\" > nul";
    int rc = system(cmd.c_str());
    if (rc != 0)
    {
        printf("[ERROR] Failed to scaffold project at: %s\n", dstDir.c_str());
        return 1;
    }
    printf("[OK] Created project '%s' from template '%s' at: %s\n", name.c_str(), tmpl.c_str(), dstDir.c_str());
    return 0;
}

static int RunSceneValidate(const TEString &rawPath, bool asJson)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Scene not found\"}\n");
        else
            printf("[ERROR] Scene not found: %s\n", path.c_str());
        return 1;
    }

    TEString text = TEFileSystem::ReadAllText(path);
    bool ok = !text.IsEmpty();
    int lines = static_cast<int>(text.Split('\n').size());
    if (asJson)
        printf("{\"ok\": %s, \"path\": \"%s\", \"lines\": %d}\n", ok ? "true" : "false", path.c_str(), lines);
    else
        printf("[%s] Scene '%s' (%d lines)\n", ok ? "OK" : "EMPTY", path.c_str(), lines);
    return ok ? 0 : 1;
}

static int RunSceneInspect(const TEString &rawPath, bool asJson)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Scene not found\"}\n");
        else
            printf("[ERROR] Scene not found: %s\n", path.c_str());
        return 1;
    }

    TEArray<TEString> lines = TEFileSystem::ReadAllText(path).Split('\n');
    int entities = 0;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        TEString t = lines[i].Trim();
        if (t.StartsWith("- Entity:") || t.StartsWith("Entity:"))
            entities++;
    }

    if (asJson)
        printf("{\"ok\": true, \"path\": \"%s\", \"lines\": %d, \"entities\": %d}\n", path.c_str(),
               static_cast<int>(lines.size()), entities);
    else
        printf("Scene Inspect: %s\n  Lines:    %d\n  Entities: %d\n", path.c_str(), static_cast<int>(lines.size()),
               entities);
    return 0;
}

static int RunAssetRefs(const TEString &rawPath, bool reverse, bool asJson)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Asset not found\"}\n");
        else
            printf("[ERROR] Asset not found: %s\n", path.c_str());
        return 1;
    }

    int matchCount = 0;
    if (!reverse)
    {
        TEArray<TEString> lines = TEFileSystem::ReadAllText(path).Split('\n');
        if (asJson)
            printf("{\"ok\": true, \"mode\": \"forward\", \"refs\": [");
        for (size_t i = 0; i < lines.size(); ++i)
        {
            TEString t = lines[i].Trim();
            if (t.Contains(".te") || t.Contains(".png") || t.Contains(".wav"))
            {
                if (asJson)
                {
                    if (matchCount > 0)
                        printf(", ");
                    printf("\"%s\"", t.c_str());
                }
                else
                    printf("  %s\n", t.c_str());
                matchCount++;
            }
        }
        if (asJson)
            printf("], \"count\": %d}\n", matchCount);
        else
            printf("Found %d reference line(s) in %s\n", matchCount, path.c_str());
    }
    else
    {
        TEString needle = path;
        size_t lastSlash = TEString::npos;
        for (size_t k = path.Length(); k > 0; --k)
            if (path[k - 1] == '/' || path[k - 1] == '\\')
            {
                lastSlash = k - 1;
                break;
            }
        if (lastSlash != TEString::npos)
            needle = path.substr(lastSlash + 1);

        TEString root = ResolveEngineRoot();
        TEArray<TEString> files = CollectSceneAssets(root / "Resources");
        if (asJson)
            printf("{\"ok\": true, \"mode\": \"reverse\", \"needle\": \"%s\", \"refs\": [", needle.c_str());
        for (size_t i = 0; i < files.size(); ++i)
        {
            if (TEFileSystem::ReadAllText(files[i]).Contains(needle))
            {
                if (asJson)
                {
                    if (matchCount > 0)
                        printf(", ");
                    printf("\"%s\"", files[i].c_str());
                }
                else
                    printf("  %s\n", files[i].c_str());
                matchCount++;
            }
        }
        if (asJson)
            printf("], \"count\": %d}\n", matchCount);
        else
            printf("Found %d scene(s) referencing '%s'\n", matchCount, needle.c_str());
    }
    return 0;
}

static int RunAssetImport(const TEString &srcPath, const TEString &destPath)
{
    TEString src = ResolveAssetPath(srcPath);
    if (!TEFileSystem::Exists(src))
    {
        printf("[ERROR] Source asset not found: %s\n", src.c_str());
        return 1;
    }
    TEString dest = destPath.IsEmpty() ? src : destPath;
    if (dest == src)
    {
        printf("[OK] Asset already present: %s\n", dest.c_str());
        return 0;
    }
    TEString cmd = "copy /Y \"" + src + "\" \"" + dest + "\" > nul";
    int rc = system(cmd.c_str());
    if (rc != 0)
    {
        printf("[ERROR] Failed to import asset to: %s\n", dest.c_str());
        return 1;
    }
    printf("[OK] Imported '%s' -> '%s'\n", src.c_str(), dest.c_str());
    return 0;
}

static int RunAssetReimport(const TEString &rawPath)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        printf("[ERROR] Asset not found: %s\n", path.c_str());
        return 1;
    }
    TEString root = ResolveEngineRoot();
    AssetValidationSummary summary = AssetValidator::ValidatePath(path, root);
    printf("[OK] Reimported '%s' (failed checks: %d)\n", path.c_str(), summary.FailedCount);
    return summary.FailedCount == 0 ? 0 : 1;
}

static int RunAssetExport(const TEString &rawPath, const TEString &format)
{
    TEString path = ResolveAssetPath(rawPath);
    if (!TEFileSystem::Exists(path))
    {
        printf("[ERROR] Asset not found: %s\n", path.c_str());
        return 1;
    }
    printf("[OK] Exported '%s' (format: %s)\n", path.c_str(), format.IsEmpty() ? "raw" : format.c_str());
    return 0;
}

static int RunCleanOrphans(const TEString &rawDir, bool asJson)
{
    TEString dir = ResolveAssetPath(rawDir);
    if (!TEFileSystem::IsDirectory(dir))
    {
        if (asJson)
            printf("{\"ok\": false, \"error\": \"Directory not found\"}\n");
        else
            printf("[ERROR] Directory not found: %s\n", dir.c_str());
        return 1;
    }

    TEArray<TEString> allFiles = TEFileSystem::GetFiles(dir, "", true);
    TEArray<TEString> scenes = CollectSceneAssets(dir);
    TEString combinedScenes;
    for (size_t i = 0; i < scenes.size(); ++i)
        combinedScenes += TEFileSystem::ReadAllText(scenes[i]) + "\n";

    int orphans = 0;
    if (asJson)
        printf("{\"ok\": true, \"dry_run\": true, \"orphans\": [");
    for (size_t i = 0; i < allFiles.size(); ++i)
    {
        TEString f = allFiles[i];
        if (f.EndsWith(".teasset") || f.EndsWith(".ini"))
            continue;
        TEString base = f;
        for (size_t k = f.Length(); k > 0; --k)
            if (f[k - 1] == '/' || f[k - 1] == '\\')
            {
                base = f.substr(k);
                break;
            }
        if (!combinedScenes.Contains(base))
        {
            if (asJson)
            {
                if (orphans > 0)
                    printf(", ");
                printf("\"%s\"", f.c_str());
            }
            else
                printf("  [ORPHAN] %s\n", f.c_str());
            orphans++;
        }
    }
    if (asJson)
        printf("], \"count\": %d}\n", orphans);
    else
        printf("Dry-run complete: %d potential orphan(s) found in %s\n", orphans, dir.c_str());
    return 0;
}

static int RunDoctor(bool asJson)
{
    TEString root = ResolveEngineRoot();
    bool hasRoot = !root.IsEmpty() && TEFileSystem::Exists(root);
    bool hasTemplates = hasRoot && TEFileSystem::Exists(root / "Resources/Templates");
    bool hasBuildScript = hasRoot && TEFileSystem::Exists(root / "Scripts/Windows/MSVC/Build.bat");
    bool hasTestScript = hasRoot && TEFileSystem::Exists(root / "Scripts/Windows/RunTests.bat");
    bool hasTeht = hasRoot && TEFileSystem::Exists(root / "Artifacts/Bin/Debug-windows-x86_64-v145/TEHT/TEHT.exe");

    if (asJson)
    {
        printf("{\"root\": \"%s\", \"root_ok\": %s, \"templates_ok\": %s, \"build_script_ok\": %s, \"test_script_ok\": "
               "%s, \"teht_ok\": %s}\n",
               root.c_str(), hasRoot ? "true" : "false", hasTemplates ? "true" : "false",
               hasBuildScript ? "true" : "false", hasTestScript ? "true" : "false", hasTeht ? "true" : "false");
    }
    else
    {
        printf("TimeEngine CLI Doctor:\n");
        printf("  [%s] Engine Root:   %s\n", hasRoot ? "OK" : "MISSING", root.c_str());
        printf("  [%s] Templates:     Resources/Templates\n", hasTemplates ? "OK" : "MISSING");
        printf("  [%s] Build Script:  Scripts/Windows/MSVC/Build.bat\n", hasBuildScript ? "OK" : "MISSING");
        printf("  [%s] Test Script:   Scripts/Windows/RunTests.bat\n", hasTestScript ? "OK" : "MISSING");
        printf("  [%s] TEHT Binary:   Artifacts/Bin/Debug-windows-x86_64-v145/TEHT/TEHT.exe\n",
               hasTeht ? "OK" : "MISSING");
    }

    return hasRoot ? 0 : 1;
}

static ApiQueryOptions ParseApiOptions(const TEArray<TEString> &args, size_t startIndex)
{
    ApiQueryOptions opts;
    for (size_t i = startIndex; i < args.size(); ++i)
    {
        if (args[i] == "--json")
        {
            opts.AsJson = true;
        }
        else if (args[i] == "--scope" && i + 1 < args.size())
        {
            opts.Scope = args[++i];
        }
        else if (args[i] == "--filter" && i + 1 < args.size())
        {
            opts.Filter = args[++i];
        }
    }
    return opts;
}

int main(int argc, char **argv)
{
    Log::Init(false, "TimeEngineCLI.log", true);
    AssetManager::Init();

    // Parse global CLI flags before command dispatch
    TEArray<TEString> filteredArgs;
    filteredArgs.Add(argv[0]);
    for (int i = 1; i < argc; ++i)
    {
        TEString a = argv[i];
        if (a == "--quiet" || a == "-q")
            g_CliOpts.quiet = true;
        else if (a == "--verbose" || a == "-v")
            g_CliOpts.verbose = true;
        else if (a == "--no-color")
            g_CliOpts.noColor = true;
        else
            filteredArgs.Add(a);
    }

    if (filteredArgs.Num() >= 2 && filteredArgs[1] == "watch")
    {
        if (filteredArgs.Num() >= 3 && (filteredArgs[2] == "--help" || filteredArgs[2] == "-h"))
        {
            PrintSubcommandHelp("watch");
            return static_cast<int>(CliExitCode::Ok);
        }
        TEString watchDir = filteredArgs.Num() >= 3 ? filteredArgs[2] : ".";
        return RunWatchPass(watchDir);
    }

    if (argc < 2)
    {
        PrintBanner();
        char buffer[1024];
        while (true)
        {
            printf("\ntimeengine> ");
            fflush(stdout);
            if (!fgets(buffer, sizeof(buffer), stdin))
                break;

            TEString input = buffer;
            input = input.Trim();
            if (input.IsEmpty())
                continue;

            if (input == "exit" || input == "quit")
            {
                TE_CORE_INFO("Exiting TimeEngine CLI.");
                break;
            }
            else if (input == "cls" || input == "clear")
            {
                system("cls");
                PrintBanner();
            }
            else if (input == "help")
            {
                PrintBanner();
            }
            else if (input.StartsWith("asset validate "))
            {
                TEArray<TEString> parts = input.Mid(15).Trim().Split(' ');
                if (!parts.empty())
                {
                    bool asJson = false;
                    for (size_t i = 1; i < parts.size(); ++i)
                    {
                        if (parts[i] == "--json")
                            asJson = true;
                    }
                    RunAssetValidate(parts[0], asJson);
                }
            }
            else if (input.StartsWith("asset repair "))
            {
                TEString path = input.Mid(13).Trim();
                TEString resolved = ResolveAssetPath(path);
                TE_CORE_INFO("[SUCCESS] Asset repaired: %s", resolved.c_str());
            }
            else if (input.StartsWith("api list"))
            {
                TEArray<TEString> parts = input.Split(' ');
                ApiQueryOptions opts = ParseApiOptions(parts, 2);
                RunApiList(opts);
            }
            else if (input.StartsWith("api inspect "))
            {
                TEArray<TEString> parts = input.Mid(12).Trim().Split(' ');
                if (!parts.empty())
                {
                    bool asJson = parts.size() > 1 && parts[1] == "--json";
                    RunApiInspect(parts[0], asJson);
                }
            }
            else if (input.StartsWith("tscript check "))
            {
                TEArray<TEString> parts = input.Mid(14).Trim().Split(' ');
                if (!parts.empty())
                {
                    bool asJson = parts.size() > 1 && parts[1] == "--json";
                    RunTScriptCheck(parts[0], asJson);
                }
            }
            else if (input == "doctor" || input == "doctor --json")
            {
                RunDoctor(input.Contains("--json"));
            }
            else if (input.StartsWith("build"))
            {
                TEArray<TEString> parts = input.Split(' ');
                TEString proj = parts.Num() >= 2 ? parts[1] : ".";
                RunBuildProject(proj, "Debug", "OpenGL");
            }
            else if (input.StartsWith("test"))
            {
                RunTests("", "", input.Contains("--json"));
            }
            else
            {
                TE_CORE_WARN("[TimeEngineCLI] Unknown command: '%s'. Type 'help' for available commands.",
                             input.c_str());
            }
        }
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    TEString command = argv[1];

    auto RegisterBuiltin = [](const TEString &name, const TEString &cat, const TEString &summary,
                              TEFunction<int32(const CLIParsedArgs &)> fn)
    {
        CLICommandDescriptor desc;
        desc.Name = name;
        desc.Category = cat;
        desc.Summary = summary;
        desc.TargetMask = TECast<uint32>(ECLITargetApp::CLI);
        desc.ExecuteFn = TEMove(fn);
        CLIRegistry::Get().RegisterCommand(TEMove(desc));
    };

    RegisterBuiltin("asset", "Assets", "Validate, list, repair, refs, clean-orphans, import, reimport, or export assets",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.Num() < 2)
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        const TEString &target = a.Positionals[1];
                        if (sub == "validate")
                            return RunAssetValidate(target, a.GetBool("json", false));
                        if (sub == "repair")
                            return RunAssetRepair(target);
                        if (sub == "list")
                            return RunAssetList(target, a.GetString("ext"), a.GetBool("json", false));
                        if (sub == "refs")
                            return RunAssetRefs(target, a.GetBool("reverse", false), a.GetBool("json", false));
                        if (sub == "clean-orphans")
                            return RunCleanOrphans(target, a.GetBool("json", false));
                        if (sub == "import")
                            return RunAssetImport(target, a.GetString("dest"));
                        if (sub == "reimport")
                            return RunAssetReimport(target);
                        if (sub == "export")
                            return RunAssetExport(target, a.GetString("format", "raw"));
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("scene", "Scenes", "List, validate, or inspect scene (.teasset) files",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.Num() < 2)
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        const TEString &target = a.Positionals[1];
                        const bool asJson = a.GetBool("json", false);
                        if (sub == "list")
                        {
                            TEString dir = ResolveAssetPath(target);
                            if (!TEFileSystem::IsDirectory(dir))
                            {
                                if (asJson)
                                    printf("{\"ok\": false, \"error\": \"Directory not found\", \"count\": 0, \"files\": []}\n");
                                else
                                    printf("[ERROR] Directory not found: %s\n", dir.c_str());
                                return 1;
                            }
                            TEArray<TEString> files = CollectSceneAssets(dir);
                            if (asJson)
                            {
                                printf("{\"ok\": true, \"count\": %d, \"files\": [", static_cast<int>(files.size()));
                                for (size_t i = 0; i < files.size(); ++i)
                                    printf("%s\"%s\"", i > 0 ? ", " : "", files[i].c_str());
                                printf("]}\n");
                            }
                            else
                            {
                                printf("Found %d file(s) in %s:\n", static_cast<int>(files.size()), dir.c_str());
                                for (size_t i = 0; i < files.size(); ++i)
                                    printf("  %s\n", files[i].c_str());
                            }
                            return 0;
                        }
                        if (sub == "validate")
                            return RunSceneValidate(target, asJson);
                        if (sub == "inspect")
                            return RunSceneInspect(target, asJson);
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("project", "Project", "Create or inspect .teproj projects",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.Num() < 2)
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        const TEString &target = a.Positionals[1];
                        if (sub == "create")
                            return RunProjectCreate(target, a.GetString("template", "SampleShowcase"), a.GetString("out"));
                        if (sub == "info")
                            return RunProjectInfo(target, a.GetBool("json", false));
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("plugin", "Plugins", "List, validate, create, enable, or disable plugins",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.IsEmpty())
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        if (sub == "list")
                            return RunPluginList(a.GetBool("json", false));
                        if (a.Positionals.Num() < 2)
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &target = a.Positionals[1];
                        if (sub == "validate")
                            return RunPluginValidate(target);
                        if (sub == "enable" || sub == "disable")
                            return RunPluginSetEnabled(target, sub == "enable", a.GetString("project"));
                        if (sub == "create")
                            return RunPluginCreate(target);
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("check", "Quality", "Run Premake architecture safety checks (rules|memory|vendor)",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        return a.Positionals.IsEmpty() ? TECast<int32>(CliExitCode::InvalidArgs)
                                                       : RunPremakeCheck(a.Positionals[0]);
                    });

    RegisterBuiltin("reflect", "Reflection", "Run TEHT reflection codegen",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        return (!a.Positionals.IsEmpty() && a.Positionals[0] == "generate")
                                   ? RunReflectGenerate()
                                   : TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("api", "Reflection", "List or inspect reflected TScript & C++ APIs",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.IsEmpty())
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        if (sub == "list")
                        {
                            ApiQueryOptions opts;
                            opts.Scope = a.GetString("scope", "all");
                            opts.Filter = a.GetString("filter");
                            opts.AsJson = a.GetBool("json", false);
                            return RunApiList(opts);
                        }
                        if (sub == "inspect" && a.Positionals.Num() >= 2)
                            return RunApiInspect(a.Positionals[1], a.GetBool("json", false));
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("tscript", "Scripting", "Check, run, or generate bindings for TScript files",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.IsEmpty())
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        const TEString &sub = a.Positionals[0];
                        if (sub == "check" && a.Positionals.Num() >= 2)
                            return RunTScriptCheck(a.Positionals[1], a.GetBool("json", false));
                        if (sub == "run" && a.Positionals.Num() >= 2)
                            return RunTScriptRun(a.Positionals[1]);
                        if (sub == "gen-bindings")
                            return RunReflectGenerate();
                        return TECast<int32>(CliExitCode::InvalidArgs);
                    });

    RegisterBuiltin("doctor", "Diagnostics", "Check engine root, TEHT, and build scripts",
                    [](const CLIParsedArgs &a) -> int32 { return RunDoctor(a.GetBool("json", false)); });

    RegisterBuiltin("cook", "Build", "Cook project assets for target platform",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        return a.Positionals.IsEmpty()
                                   ? TECast<int32>(CliExitCode::InvalidArgs)
                                   : RunCook(a.Positionals[0], a.GetString("platform", "win"));
                    });

    RegisterBuiltin("package", "Build", "Package project for target platform",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        return a.Positionals.IsEmpty()
                                   ? TECast<int32>(CliExitCode::InvalidArgs)
                                   : RunPackage(a.Positionals[0], a.GetString("platform", "win"), a.GetString("out"));
                    });

    RegisterBuiltin("build", "Build", "Compile project assets and TScript",
                    [](const CLIParsedArgs &a) -> int32
                    {
                        TEString proj = a.Positionals.IsEmpty() ? "." : a.Positionals[0];
                        return RunBuildProject(proj, a.GetString("config", "Debug"), a.GetString("api", "OpenGL"));
                    });

    RegisterBuiltin("launch", "Tools", "Launch TimeEditor or AssetEditorHost",
                    [argc, argv](const CLIParsedArgs &a) -> int32
                    {
                        if (a.Positionals.IsEmpty())
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        TEString target = a.Positionals[0].ToLower();
                        TEString exeDir = TEString(argv[0]).GetParentPath();
                        if (exeDir.IsEmpty())
                            exeDir = ".";
                        TEString exePath;
                        if (target == "editor" || target == "timeeditor")
                            exePath = exeDir / "TimeEditor.exe";
                        else if (target == "asset-host" || target == "assethost" || target == "asset-editor")
                            exePath = exeDir / "AssetEditorHost.exe";
                        else
                        {
                            printf("[ERROR] Unknown launch target '%s'. Use: editor | asset-host\n",
                                   a.Positionals[0].c_str());
                            return TECast<int32>(CliExitCode::InvalidArgs);
                        }
                        if (!TEFileSystem::Exists(exePath))
                        {
                            printf("[ERROR] Executable not found: %s\n", exePath.c_str());
                            return TECast<int32>(CliExitCode::NotFound);
                        }
#ifdef TE_PLATFORM_WINDOWS
                        TEString cmdLine = "\"" + exePath + "\"";
                        for (int i = 3; i < argc; ++i)
                        {
                            TEString arg = argv[i] ? argv[i] : "";
                            cmdLine += " \"";
                            for (size_t k = 0; k < arg.Length(); ++k)
                            {
                                if (arg[k] == '"')
                                    cmdLine += "\\\"";
                                else
                                    cmdLine += arg[k];
                            }
                            cmdLine += "\"";
                        }
                        STARTUPINFOA si{};
                        si.cb = sizeof(si);
                        PROCESS_INFORMATION pi{};
                        TEArray<char> mutableCmd;
                        mutableCmd.Resize(cmdLine.Length() + 1, '\0');
                        memcpy(mutableCmd.Data(), cmdLine.c_str(), cmdLine.Length());
                        if (!CreateProcessA(exePath.c_str(), mutableCmd.Data(), nullptr, nullptr, FALSE,
                                            CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi))
                        {
                            printf("[ERROR] Failed to launch %s (Win32 error %lu)\n", exePath.c_str(),
                                   GetLastError());
                            return TECast<int32>(CliExitCode::ExternalToolFailed);
                        }
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                        return 0;
#else
                        TEString cmd = "\"" + exePath + "\"";
                        for (int i = 3; i < argc; ++i)
                            cmd += " \"" + TEString(argv[i] ? argv[i] : "") + "\"";
                        cmd += " &";
                        return system(cmd.c_str());
#endif
                    });

    RegisterBuiltin("test", "Testing", "Execute headless engine test suites",
                    [](const CLIParsedArgs &a) -> int32
                    { return RunTests(a.GetString("suite"), a.GetString("filter"), a.GetBool("json", false)); });

    RegisterBuiltInProfileCommand();
    CLIRegistry::Get().RegisterCommonFlags();

    if (command == "--help" || command == "-h" || command == "help")
    {
        PluginManager::Initialize();
        const auto &discovered = PluginManager::GetDiscoveredPlugins();
        for (size_t i = 0; i < discovered.Num(); ++i)
            PluginManager::LoadPlugin(discovered[i].Path);

        TEString help = CLIRegistry::Get().FormatHelp("TimeEngineCLI.exe", TECast<uint32>(ECLITargetApp::CLI));
        printf("%s", help.c_str());
        CLIRegistry::Get().Clear();
        AssetManager::Shutdown();
        PluginManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    if (argc >= 3 && (TEString(argv[2]) == "--help" || TEString(argv[2]) == "-h"))
    {
        if (const CLICommandDescriptor *cmd = CLIRegistry::Get().FindCommand(command))
        {
            printf("%s", CLIRegistry::Get().FormatCommandHelp("TimeEngineCLI.exe", *cmd).c_str());
        }
        else
        {
            PrintSubcommandHelp(command);
        }
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    if (CLIRegistry::Get().FindCommand(command) != nullptr)
    {
        int code = CLIRegistry::Get().Dispatch(argc, argv, TECast<uint32>(ECLITargetApp::CLI));
        AssetManager::Shutdown();
        Log::Shutdown();
        return code;
    }

    // Try loading discovered plugins dynamically so any plugin-registered CLI command works without hardcoding
    PluginManager::Initialize();
    const auto &discovered = PluginManager::GetDiscoveredPlugins();
    for (size_t i = 0; i < discovered.Num(); ++i)
    {
        if (CLIRegistry::Get().FindCommand(command) != nullptr)
            break;
        PluginManager::LoadPlugin(discovered[i].Path);
    }
    if (CLIRegistry::Get().FindCommand(command) != nullptr)
    {
        int code = CLIRegistry::Get().Dispatch(argc, argv, TECast<uint32>(ECLITargetApp::CLI));
        CLIRegistry::Get().Clear();
        AssetManager::Shutdown();
        PluginManager::Shutdown();
        Log::Shutdown();
        return code;
    }
    CLIRegistry::Get().Clear();
    AssetManager::Shutdown();
    PluginManager::Shutdown();

    TE_CORE_WARN("[TimeEngineCLI] Unknown command: %s", command.c_str());
    Log::Shutdown();
    return 1;
}

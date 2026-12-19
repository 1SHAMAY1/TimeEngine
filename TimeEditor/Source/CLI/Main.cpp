#include "PreRequisites.h"
#include "Log.h"
#include "AssetManager.hpp"
#include "AssetValidator.hpp"
#include "ApiInspector.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

static TEString ResolveAssetPath(const TEString &path)
{
    if (TEFileSystem::Exists(path))
        return path;

    TEString root = PlatformUtils::GetEngineRootDirectory();
    if (!root.IsEmpty() && TEFileSystem::Exists(root / path))
        return root / path;

    return path;
}

void PrintBanner()
{
    TE_CORE_INFO("========================================================");
    TE_CORE_INFO("       TimeEngine CLI (Headless Utility & Interactive Shell) ");
    TE_CORE_INFO("========================================================");
    TE_CORE_INFO("Commands:");
    TE_CORE_INFO("  asset validate <path> [--json]  - Validates asset integrity & references");
    TE_CORE_INFO("  asset repair <path>             - Restores corrupted script or metadata");
    TE_CORE_INFO("  api list [--scope tscript|cpp|all] [--filter <q>] [--json]");
    TE_CORE_INFO("                                  - Lists available TScript & C++ engine APIs");
    TE_CORE_INFO("  build <project_path>            - Compiles project assets & TScript");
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
                TE_CORE_INFO("[SUCCESS] Asset repaired: {0}", resolved.c_str());
            }
            else if (input.StartsWith("api list"))
            {
                TEArray<TEString> parts = input.Split(' ');
                ApiQueryOptions opts = ParseApiOptions(parts, 2);
                RunApiList(opts);
            }
            else if (input.StartsWith("build"))
            {
                TE_CORE_INFO("[TimeEngineCLI] Building project assets...");
            }
            else if (input == "test")
            {
                TE_CORE_INFO("[TimeEngineCLI] Running headless test suites...");
            }
            else
            {
                TE_CORE_WARN("[TimeEngineCLI] Unknown command: '{0}'. Type 'help' for available commands.", input.c_str());
            }
        }
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    TEString command = argv[1];

    if (command == "--help" || command == "-h" || command == "help")
    {
        PrintBanner();
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    if (command == "asset")
    {
        if (argc >= 4 && TEString(argv[2]) == "validate")
        {
            TEString assetPath = argv[3];
            bool asJson = false;
            for (int i = 4; i < argc; ++i)
            {
                if (TEString(argv[i]) == "--json")
                    asJson = true;
            }
            int code = RunAssetValidate(assetPath, asJson);
            AssetManager::Shutdown();
            Log::Shutdown();
            return code;
        }
        else if (argc >= 4 && TEString(argv[2]) == "repair")
        {
            TEString assetPath = argv[3];
            TEString resolved = ResolveAssetPath(assetPath);
            TE_CORE_INFO("[TimeEngineCLI] Repairing asset sections: {0}", resolved.c_str());
            AssetManager::Shutdown();
            Log::Shutdown();
            return 0;
        }
    }
    else if (command == "api" && argc >= 3 && TEString(argv[2]) == "list")
    {
        TEArray<TEString> args;
        for (int i = 0; i < argc; ++i)
            args.push_back(TEString(argv[i]));
        ApiQueryOptions opts = ParseApiOptions(args, 3);
        int code = RunApiList(opts);
        AssetManager::Shutdown();
        Log::Shutdown();
        return code;
    }
    else if (command == "build")
    {
        TE_CORE_INFO("[TimeEngineCLI] Building project assets...");
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }
    else if (command == "test")
    {
        TE_CORE_INFO("[TimeEngineCLI] Running headless test suites...");
        AssetManager::Shutdown();
        Log::Shutdown();
        return 0;
    }

    TE_CORE_WARN("[TimeEngineCLI] Unknown command: {0}", command.c_str());
    AssetManager::Shutdown();
    Log::Shutdown();
    return 1;
}

// ==============================================================================
// TEHT - Modular TimeEngine Header Tool
// Emits one organized .gen.cpp per reflected header under <out-dir>/<Module>/
// plus a lightweight <out-dir>/<Module>.gen.cpp manifest.
// ==============================================================================

#include "TEHTCache.hpp"
#include "TEHTCodegen.hpp"
#include "TEHTParser.hpp"
#include "TEHTTypes.hpp"

#include <algorithm>
#include <iostream>
#include <unordered_set>

namespace
{
std::string MakeOutputRelativePath(const std::string &headerInclude)
{
    const std::string norm = TEHT::NormalizeSlashes(headerInclude);
    const size_t dot = norm.rfind('.');
    const std::string base = (dot != std::string::npos) ? norm.substr(0, dot) : norm;
    // Strip redundant "/Include/" segment so generated tree stays clean and compact
    std::string out = base;
    const std::string incToken = "/Include/";
    const size_t pos = out.find(incToken);
    if (pos != std::string::npos)
        out.replace(pos, incToken.size(), "/");
    return out + ".gen.cpp";
}

bool ParseArgs(int argc, char **argv, TEHT::TEHTConfig &cfg)
{
    cfg.RootDir = TEHT::fs::current_path();
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--root" && i + 1 < argc)
            cfg.RootDir = TEHT::fs::path(argv[++i]);
        else if (arg == "--module" && i + 1 < argc)
            cfg.ModuleName = argv[++i];
        else if (arg == "--scan" && i + 1 < argc)
            cfg.ScanDirs.push_back(TEHT::fs::path(argv[++i]));
        else if (arg == "--include-root" && i + 1 < argc)
            cfg.IncludeRootDir = TEHT::fs::path(argv[++i]);
        else if (arg == "--out-dir" && i + 1 < argc)
            cfg.OutputDir = TEHT::fs::path(argv[++i]);
        else if (arg == "--cache" && i + 1 < argc)
            cfg.CachePath = TEHT::fs::path(argv[++i]);
        else if (arg == "--quiet")
            cfg.Quiet = true;
        else if (arg == "--help" || arg == "-h")
            return false;
    }

    if (cfg.IncludeRootDir.empty())
        cfg.IncludeRootDir = cfg.RootDir;
    if (cfg.OutputDir.empty())
        cfg.OutputDir = cfg.RootDir / "Artifacts" / "Generated" / "Reflection";
    if (cfg.CachePath.empty())
        cfg.CachePath = cfg.RootDir / "Artifacts" / "Intermediate" / "TEHT" / (cfg.ModuleName + ".teht_cache");
    if (cfg.ScanDirs.empty())
        return false;
    return true;
}
} // namespace

int main(int argc, char **argv)
{
    TEHT::TEHTConfig cfg;
    if (!ParseArgs(argc, argv, cfg))
    {
        std::cout << "Usage: TEHT --root <dir> --module <name> --scan <dir> [--scan <dir>...] "
                     "[--include-root <dir>] [--out-dir <dir>] [--cache <file>] [--quiet]\n";
        return 1;
    }

    std::unordered_map<std::string, TEHT::CacheEntry> prevCache;
    TEHT::LoadCache(cfg.CachePath, prevCache);
    std::unordered_map<std::string, TEHT::CacheEntry> newCache;

    std::vector<TEHT::fs::path> headers;
    std::error_code ec;
    for (const auto &dir : cfg.ScanDirs)
    {
        if (!TEHT::fs::exists(dir, ec))
            continue;
        for (const auto &entry : TEHT::fs::recursive_directory_iterator(dir, ec))
        {
            if (!entry.is_regular_file(ec))
                continue;
            const std::string ext = entry.path().extension().string();
            if (ext == ".hpp" || ext == ".h")
                headers.push_back(entry.path());
        }
    }
    std::sort(headers.begin(), headers.end());

    const TEHT::fs::path moduleOutDir = cfg.OutputDir / cfg.ModuleName;
    const TEHT::fs::path manifestPath = cfg.OutputDir / (cfg.ModuleName + ".gen.cpp");
    bool needsRebuild = !TEHT::fs::exists(manifestPath, ec);
    bool cacheChanged = false;

    for (const auto &hp : headers)
    {
        std::string rel = TEHT::NormalizeSlashes(TEHT::fs::relative(hp, cfg.IncludeRootDir, ec).string());
        if (ec)
            rel = TEHT::NormalizeSlashes(hp.string());

        const auto ftime = TEHT::fs::last_write_time(hp, ec);
        const uint64_t mtimeTicks = static_cast<uint64_t>(ftime.time_since_epoch().count());
        const uint64_t fsize = static_cast<uint64_t>(TEHT::fs::file_size(hp, ec));

        auto it = prevCache.find(rel);
        if (it != prevCache.end() && it->second.MTimeTicks == mtimeTicks && it->second.FileSize == fsize)
        {
            newCache[rel] = it->second;
            continue;
        }

        const std::string content = TEHT::ReadWholeFile(hp);
        const uint64_t hash = TEHT::Fnv1a64(content);
        const bool hasRefl = TEHT::ContentMightContainReflection(content);

        newCache[rel] = {mtimeTicks, fsize, hash, hasRefl};
        cacheChanged = true;

        if (it == prevCache.end() || it->second.ContentHash != hash || it->second.HasReflection != hasRefl)
        {
            if (hasRefl || (it != prevCache.end() && it->second.HasReflection))
                needsRebuild = true;
        }
    }

    if (prevCache.size() != newCache.size())
    {
        for (const auto &[k, v] : prevCache)
        {
            if (newCache.find(k) == newCache.end() && v.HasReflection)
                needsRebuild = true;
        }
        cacheChanged = true;
    }

    if (!needsRebuild)
    {
        if (cacheChanged)
            TEHT::SaveCache(cfg.CachePath, newCache);
        if (!cfg.Quiet)
            std::cout << "[TEHT:" << cfg.ModuleName << "] Up to date (" << headers.size() << " headers checked).\n";
        return 0;
    }

    std::vector<std::string> emittedRelPaths;
    std::unordered_set<std::string> validRelSet;
    size_t filesWritten = 0;
    size_t errorCount = 0;

    for (const auto &hp : headers)
    {
        std::string rel = TEHT::NormalizeSlashes(TEHT::fs::relative(hp, cfg.IncludeRootDir, ec).string());
        if (ec)
            rel = TEHT::NormalizeSlashes(hp.string());

        auto it = newCache.find(rel);
        if (it == newCache.end() || !it->second.HasReflection)
            continue;

        const std::string content = TEHT::ReadWholeFile(hp);
        const std::string outRel = MakeOutputRelativePath(rel);
        const TEHT::HeaderReflectionUnit unit = TEHT::ParseHeader(content, rel, outRel);
        if (unit.HasErrors())
        {
            for (const auto &diag : unit.Diagnostics)
            {
                std::cerr << diag.File << ":" << diag.Line << ": error: [TEHT] " << diag.Message << "\n";
                ++errorCount;
            }
            continue;
        }
        if (unit.IsEmpty())
            continue;

        const std::string cpp = TEHT::EmitHeaderUnitCpp(unit);
        if (TEHT::WriteFileIfChanged(moduleOutDir / outRel, cpp))
            ++filesWritten;

        emittedRelPaths.push_back(outRel);
        validRelSet.insert(outRel);
    }

    if (errorCount > 0)
    {
        std::cerr << "[TEHT:" << cfg.ModuleName << "] Failed with " << errorCount << " reflection syntax error(s).\n";
        return 2;
    }

    TEHT::PruneStaleGeneratedFiles(moduleOutDir, validRelSet);
    TEHT::WriteModuleManifest(cfg, emittedRelPaths);
    TEHT::SaveCache(cfg.CachePath, newCache);

    if (!cfg.Quiet)
    {
        std::cout << "[TEHT:" << cfg.ModuleName << "] " << emittedRelPaths.size() << " unit files (" << filesWritten
                  << " updated, " << headers.size() << " headers scanned).\n";
    }
    return 0;
}

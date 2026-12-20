#include "TEHTCache.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace TEHT
{
uint64_t Fnv1a64(const std::string &data)
{
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data)
    {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string ReadWholeFile(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
        return "";
    std::ostringstream oss;
    oss << in.rdbuf();
    return oss.str();
}

std::string NormalizeSlashes(const std::string &s)
{
    std::string out = s;
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

bool LoadCache(const fs::path &cachePath, std::unordered_map<std::string, CacheEntry> &outCache)
{
    std::ifstream in(cachePath);
    if (!in.is_open())
        return false;

    std::string line;
    if (!std::getline(in, line) || line != "TEHT_CACHE_V2")
        return false;

    while (std::getline(in, line))
    {
        if (line.rfind("FILE\t", 0) != 0)
            continue;
        std::istringstream iss(line);
        std::string tag, mtimeStr, sizeStr, hashStr, hasReflStr, relPath;
        if (std::getline(iss, tag, '\t') && std::getline(iss, mtimeStr, '\t') && std::getline(iss, sizeStr, '\t') &&
            std::getline(iss, hashStr, '\t') && std::getline(iss, hasReflStr, '\t') && std::getline(iss, relPath))
        {
            CacheEntry entry;
            entry.MTimeTicks = std::stoull(mtimeStr);
            entry.FileSize = std::stoull(sizeStr);
            entry.ContentHash = std::stoull(hashStr);
            entry.HasReflection = (hasReflStr == "1");
            outCache[relPath] = entry;
        }
    }
    return true;
}

void SaveCache(const fs::path &cachePath, const std::unordered_map<std::string, CacheEntry> &cache)
{
    std::error_code ec;
    fs::create_directories(cachePath.parent_path(), ec);
    std::ofstream out(cachePath, std::ios::trunc);
    if (!out.is_open())
        return;

    out << "TEHT_CACHE_V2\n";
    for (const auto &[path, entry] : cache)
    {
        out << "FILE\t" << entry.MTimeTicks << '\t' << entry.FileSize << '\t' << entry.ContentHash << '\t'
            << (entry.HasReflection ? '1' : '0') << '\t' << path << '\n';
    }
}
} // namespace TEHT

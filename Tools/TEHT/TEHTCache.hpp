#pragma once

#include "TEHTTypes.hpp"

#include <unordered_map>

namespace TEHT
{
uint64_t Fnv1a64(const std::string &data);
std::string ReadWholeFile(const fs::path &path);
std::string NormalizeSlashes(const std::string &s);

bool LoadCache(const fs::path &cachePath, std::unordered_map<std::string, CacheEntry> &outCache);
void SaveCache(const fs::path &cachePath, const std::unordered_map<std::string, CacheEntry> &cache);
} // namespace TEHT

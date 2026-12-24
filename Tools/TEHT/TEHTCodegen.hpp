#pragma once

#include "TEHTTypes.hpp"

#include <unordered_set>

namespace TEHT
{
std::string EmitHeaderUnitCpp(const HeaderReflectionUnit &unit);
bool WriteFileIfChanged(const fs::path &path, const std::string &content);
void WriteModuleManifest(const TEHTConfig &cfg, const std::vector<std::string> &relativeUnitPaths);
void PruneStaleGeneratedFiles(const fs::path &moduleOutDir, const std::unordered_set<std::string> &validRelPaths);
} // namespace TEHT

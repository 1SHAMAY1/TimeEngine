#pragma once

#include "TEHTTypes.hpp"

namespace TEHT
{
bool ContentMightContainReflection(const std::string &rawSrc);
HeaderReflectionUnit ParseHeader(const std::string &rawSrc, const std::string &headerInclude,
                                 const std::string &relativeOutputPath);
} // namespace TEHT

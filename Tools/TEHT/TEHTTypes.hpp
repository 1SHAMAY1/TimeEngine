#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace TEHT
{
namespace fs = std::filesystem;

struct CacheEntry
{
    uint64_t MTimeTicks = 0;
    uint64_t FileSize = 0;
    uint64_t ContentHash = 0;
    bool HasReflection = false;
};

enum class AccessLevel : uint8_t
{
    Public = 0,
    Protected = 1,
    Private = 2
};

struct ReflectedProperty
{
    std::string Name;
    std::string Type;
    std::string DisplayName;
    std::string Category;
    bool Replicated = false;
    bool ReadOnly = false;
    bool IsPublic = false;
    AccessLevel Access = AccessLevel::Public;
};

struct ReflectedFunction
{
    std::string Name;
    std::string DisplayName;
    std::string Category;
    bool IsStatic = false;
    bool IsPublic = false;
    AccessLevel Access = AccessLevel::Public;
};

struct ReflectedEnumValue
{
    std::string Name;
};

struct ReflectedClass
{
    std::string Name;
    std::string ParentName;
    bool HasGeneratedBody = false;
    bool IsStruct = false;
    bool IsComponent = false;
    bool IsInternal = false;
    std::string Category;
    std::string DisplayName;
    std::vector<ReflectedProperty> Properties;
    std::vector<ReflectedFunction> Functions;
};

struct ReflectedEnum
{
    std::string Name;
    bool IsBitmask = false;
    std::vector<ReflectedEnumValue> Values;
};

struct HeaderReflectionUnit
{
    std::string HeaderInclude;
    std::string RelativeOutputPath;
    std::vector<ReflectedClass> Classes;
    std::vector<ReflectedEnum> Enums;

    bool IsEmpty() const { return Classes.empty() && Enums.empty(); }
};

struct TEHTConfig
{
    fs::path RootDir;
    fs::path IncludeRootDir;
    fs::path OutputDir;
    fs::path CachePath;
    std::string ModuleName = "Engine";
    std::vector<fs::path> ScanDirs;
    bool Quiet = false;
};
} // namespace TEHT

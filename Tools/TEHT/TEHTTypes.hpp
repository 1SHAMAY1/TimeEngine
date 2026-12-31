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

enum class PropertyEditability : uint8_t
{
    EditAnywhere = 0,
    ReadOnly = 1
};

enum class PropertyPersistence : uint8_t
{
    Default = 0,
    Transient = 1,
    Config = 2
};

enum class PropertyRepType : uint8_t
{
    None = 0,
    Replicated = 1,
    OnRep = 2
};

enum class PropertyRepMethod : uint8_t
{
    Everyone = 0,
    RepOwnerOnly = 1,
    SimulatedOnly = 2,
    ServerOnly = 3
};

enum class NetReliability : uint8_t
{
    Reliable = 0,
    Unreliable = 1
};

enum class PropertySliderType : uint8_t
{
    None = 0,
    Overlay = 1,
    LabelLeft = 2,
    LabelRight = 3,
    LabelAbove = 4,
    Bare = 5
};

enum class PropertySliderThumb : uint8_t
{
    Pill = 0,
    Circle = 1,
    Rect = 2,
    Image = 3
};

enum class PropertyBoolStyle : uint8_t
{
    Toggle = 0,
    Checkbox = 1
};

enum class FunctionCallWire : uint8_t
{
    Unset = 0,
    Server = 1,
    Client = 2,
    Multicast = 3
};

enum class FunctionAuthorityGuard : uint8_t
{
    Unset = 0,
    ServerOnly = 1,
    LocalOnly = 2
};

struct ParseDiagnostic
{
    std::string File;
    int Line = 0;
    std::string Message;
};

struct ReflectedProperty
{
    std::string Name;
    std::string Type;
    std::string DisplayName;
    std::string Tooltip;
    std::string Category;
    std::string OnRepFunc;
    std::string EditCondition;
    PropertyEditability Editability = PropertyEditability::EditAnywhere;
    PropertyPersistence Persistence = PropertyPersistence::Default;
    PropertyRepType RepType = PropertyRepType::None;
    PropertyRepMethod RepMethod = PropertyRepMethod::Everyone;
    NetReliability Reliability = NetReliability::Reliable;
    bool ExplicitReliability = false;
    bool InitialOnly = false;
    bool EditConditionHides = false;
    bool HasClampMin = false;
    bool HasClampMax = false;
    double ClampMin = 0.0;
    double ClampMax = 0.0;
    PropertySliderType SliderType = PropertySliderType::None;
    PropertySliderThumb SliderThumb = PropertySliderThumb::Pill;
    bool HasExplicitThumb = false;
    PropertyBoolStyle BoolStyle = PropertyBoolStyle::Toggle;
    bool IsStatic = false;
    bool IsConst = false;
    int Line = 0;
};

struct ReflectedFunction
{
    std::string Name;
    std::string DisplayName;
    std::string Tooltip;
    std::string Category;
    bool IsStatic = false;
    bool IsConst = false;
    bool IsPure = false;
    bool IsMultiOut = false;
    bool IsAsync = false;
    bool IsCallInEditor = false;
    bool HasParams = false;
    FunctionCallWire CallWire = FunctionCallWire::Unset;
    NetReliability Reliability = NetReliability::Reliable;
    bool ExplicitReliability = false;
    FunctionAuthorityGuard AuthorityGuard = FunctionAuthorityGuard::Unset;
    int Line = 0;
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
    std::string IconKey;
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
    std::vector<ParseDiagnostic> Diagnostics;

    bool IsEmpty() const { return Classes.empty() && Enums.empty(); }
    bool HasErrors() const { return !Diagnostics.empty(); }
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

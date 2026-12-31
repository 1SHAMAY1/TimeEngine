#pragma once

#include "EngineTypes/EngineTypes.hpp"

enum class ECppClassKind : uint8
{
    Component = 0,
    DataAsset = 1,
    ViewModel = 2,
    Plugin = 3,
    Struct = 4,
    Enum = 5,
    PlainClass = 6
};

struct TE_API CppClassScaffoldRequest
{
    TEString TargetRootDir;     // Project dir or Plugin dir (contains Source/ or will be created)
    TEString ModuleName;        // Project name or Plugin name
    TEString ClassName;         // Valid C++ identifier
    TEString ParentClass;       // Optional override (defaults based on Kind)
    TEString SubFolder;         // Optional relative subfolder under Include/ or Source/
    TEString TemplatesDir;      // Optional override; defaults to <EngineRoot>/Resources/Templates/CppClasses
    TEString TeprojPath;        // Optional .teproj path to update SourceModule: true when bootstrapping
    ECppClassKind Kind = ECppClassKind::Component;
    bool PublicLayout = false;  // true => Include/ + Source/, false => Source/
    bool BootstrapGameModule = true;
};

struct TE_API CppClassScaffoldResult
{
    bool Success = false;
    bool BootstrappedModule = false;
    TEString HeaderPath;
    TEString SourcePath;
    TEString ErrorMessage;
};

class TE_API CppClassScaffolder
{
public:
    static bool IsValidIdentifier(const TEString &name);
    static TEString GetDefaultParentClass(ECppClassKind kind);
    static TEString GetTemplateBaseName(ECppClassKind kind);
    static bool Scaffold(const CppClassScaffoldRequest &request, CppClassScaffoldResult &outResult);
};

#include "PreRequisites.h"
#include "Plugin/CppClassScaffolder.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
static bool IsCppKeyword(const TEString &name)
{
    static const char *kKeywords[] = {
        "alignas", "alignof", "and",       "asm",      "auto",      "bool",     "break",    "case",
        "catch",   "char",    "class",     "const",    "constexpr", "continue", "default",  "delete",
        "do",      "double",  "else",      "enum",     "explicit",  "export",   "extern",   "false",
        "float",   "for",     "friend",    "goto",     "if",        "inline",   "int",      "long",
        "mutable", "new",     "noexcept",  "not",      "nullptr",   "operator", "or",       "private",
        "public",  "return",  "short",     "signed",   "sizeof",    "static",   "struct",   "switch",
        "this",    "throw",   "true",      "try",      "typedef",   "typename", "union",    "unsigned",
        "using",   "virtual", "void",      "volatile", "while",     "template", "protected","namespace"};
    for (const char *kw : kKeywords)
    {
        if (name == kw)
            return true;
    }
    return false;
}

static TEString ApplyTokens(const TEString &tpl, const TEString &className, const TEString &parentClass,
                            const TEString &includeHeader, const TEString &moduleName)
{
    TEString out = tpl;
    out = out.Replace("{{CLASS_NAME}}", className);
    out = out.Replace("{{PARENT_CLASS}}", parentClass);
    out = out.Replace("{{INCLUDE_HEADER}}", includeHeader);
    out = out.Replace("{{MODULE_NAME}}", moduleName);
    return out;
}

static bool NeedsSourceFile(ECppClassKind kind)
{
    return kind != ECppClassKind::Struct && kind != ECppClassKind::Enum;
}

static TEString ResolveTemplatesDir(const TEString &overrideDir)
{
    if (!overrideDir.IsEmpty())
        return overrideDir;
    TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (!engineRoot.IsEmpty())
        return engineRoot / "Resources/Templates/CppClasses";
    return "Resources/Templates/CppClasses";
}

static void EnsureTeprojSourceModuleFlag(const TEString &teprojPath)
{
    if (teprojPath.IsEmpty() || !TEFileSystem::Exists(teprojPath))
        return;

    TEString content = TEFileSystem::ReadAllText(teprojPath);
    if (content.Contains("SourceModule:"))
    {
        content = content.Replace("SourceModule: false", "SourceModule: true");
    }
    else
    {
        if (!content.IsEmpty() && content[content.Length() - 1] != '\n')
            content += "\n";
        content += "SourceModule: true\n";
    }
    TEFileSystem::WriteAllText(teprojPath, content);
}

static bool BootstrapModuleIfNeeded(const CppClassScaffoldRequest &request, const TEString &templatesDir,
                                    bool &outBootstrapped, TEString &outError)
{
    outBootstrapped = false;
    if (!request.BootstrapGameModule)
        return true;

    TEString sourceDir = request.TargetRootDir / "Source";
    if (TEFileSystem::Exists(sourceDir))
        return true;

    TEFileSystem::CreateDirectories(sourceDir);
    TEString modName = request.ModuleName.IsEmpty() ? TEString("GameModule") : request.ModuleName;
    TEString modClass = modName + "Module";

    TEString tplPath = templatesDir / "Plugin.cpp.tpl";
    TEString hppTplPath = templatesDir / "Plugin.hpp.tpl";
    if (!TEFileSystem::Exists(tplPath) || !TEFileSystem::Exists(hppTplPath))
    {
        outError = "Missing module bootstrap templates in: " + templatesDir;
        return false;
    }

    TEString hppContent = ApplyTokens(TEFileSystem::ReadAllText(hppTplPath), modClass, "IPlugin", "", modName);
    TEString cppContent =
        ApplyTokens(TEFileSystem::ReadAllText(tplPath), modClass, "IPlugin", modClass + ".hpp", modName);

    if (!TEFileSystem::WriteAllText(sourceDir / (modClass + ".hpp"), hppContent) ||
        !TEFileSystem::WriteAllText(sourceDir / (modClass + ".cpp"), cppContent))
    {
        outError = "Failed to write bootstrapped module files into: " + sourceDir;
        return false;
    }

    EnsureTeprojSourceModuleFlag(request.TeprojPath);
    outBootstrapped = true;
    return true;
}
} // namespace

bool CppClassScaffolder::IsValidIdentifier(const TEString &name)
{
    if (name.IsEmpty())
        return false;
    char c0 = name[0];
    if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_'))
        return false;
    for (size_t i = 1; i < name.Length(); ++i)
    {
        char c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return !IsCppKeyword(name);
}

TEString CppClassScaffolder::GetDefaultParentClass(ECppClassKind kind)
{
    switch (kind)
    {
    case ECppClassKind::Component:
        return "TComponent";
    case ECppClassKind::DataAsset:
        return "DataAsset";
    case ECppClassKind::ViewModel:
        return "TEViewModel";
    case ECppClassKind::Plugin:
        return "IPlugin";
    case ECppClassKind::Struct:
    case ECppClassKind::Enum:
    case ECppClassKind::PlainClass:
    default:
        return "";
    }
}

TEString CppClassScaffolder::GetTemplateBaseName(ECppClassKind kind)
{
    switch (kind)
    {
    case ECppClassKind::Component:
        return "Component";
    case ECppClassKind::DataAsset:
        return "DataAsset";
    case ECppClassKind::ViewModel:
        return "ViewModel";
    case ECppClassKind::Plugin:
        return "Plugin";
    case ECppClassKind::Struct:
        return "Struct";
    case ECppClassKind::Enum:
        return "Enum";
    case ECppClassKind::PlainClass:
    default:
        return "PlainClass";
    }
}

bool CppClassScaffolder::Scaffold(const CppClassScaffoldRequest &request, CppClassScaffoldResult &outResult)
{
    outResult = CppClassScaffoldResult{};

    if (request.TargetRootDir.IsEmpty())
    {
        outResult.ErrorMessage = "TargetRootDir is empty.";
        return false;
    }

    if (!IsValidIdentifier(request.ClassName))
    {
        outResult.ErrorMessage = "Invalid C++ identifier: " + request.ClassName;
        return false;
    }

    if (TEReflectionRegistry::Get().FindClass(request.ClassName) != nullptr ||
        TEReflectionRegistry::Get().FindStruct(request.ClassName) != nullptr ||
        TEReflectionRegistry::Get().FindEnum(request.ClassName) != nullptr)
    {
        outResult.ErrorMessage = "Type already registered in TEReflectionRegistry: " + request.ClassName;
        return false;
    }

    TEString templatesDir = ResolveTemplatesDir(request.TemplatesDir);
    TEString tplBase = GetTemplateBaseName(request.Kind);
    TEString hppTplPath = templatesDir / (tplBase + ".hpp.tpl");
    if (!TEFileSystem::Exists(hppTplPath))
    {
        outResult.ErrorMessage = "Template not found: " + hppTplPath;
        return false;
    }

    bool needsCpp = NeedsSourceFile(request.Kind);
    TEString cppTplPath = templatesDir / (tplBase + ".cpp.tpl");
    if (needsCpp && !TEFileSystem::Exists(cppTplPath))
    {
        outResult.ErrorMessage = "Source template not found: " + cppTplPath;
        return false;
    }

    TEString headerBaseDir = request.PublicLayout ? (request.TargetRootDir / "Include")
                                                  : (request.TargetRootDir / "Source");
    TEString sourceBaseDir = request.TargetRootDir / "Source";
    if (!request.SubFolder.IsEmpty())
    {
        headerBaseDir = headerBaseDir / request.SubFolder;
        sourceBaseDir = sourceBaseDir / request.SubFolder;
    }

    TEString headerPath = headerBaseDir / (request.ClassName + ".hpp");
    TEString sourcePath = sourceBaseDir / (request.ClassName + ".cpp");

    if (TEFileSystem::Exists(headerPath) || (needsCpp && TEFileSystem::Exists(sourcePath)))
    {
        outResult.ErrorMessage = "Target file already exists for class: " + request.ClassName;
        return false;
    }

    if (!BootstrapModuleIfNeeded(request, templatesDir, outResult.BootstrappedModule, outResult.ErrorMessage))
        return false;

    TEFileSystem::CreateDirectories(headerBaseDir);
    if (needsCpp)
        TEFileSystem::CreateDirectories(sourceBaseDir);

    TEString parentClass = request.ParentClass.IsEmpty() ? GetDefaultParentClass(request.Kind) : request.ParentClass;
    TEString includeHeader = request.SubFolder.IsEmpty() ? (request.ClassName + ".hpp")
                                                         : (request.SubFolder + "/" + request.ClassName + ".hpp");

    TEString hppOut =
        ApplyTokens(TEFileSystem::ReadAllText(hppTplPath), request.ClassName, parentClass, includeHeader, request.ModuleName);
    if (!TEFileSystem::WriteAllText(headerPath, hppOut))
    {
        outResult.ErrorMessage = "Failed to write header: " + headerPath;
        return false;
    }
    outResult.HeaderPath = headerPath;

    if (needsCpp)
    {
        TEString cppOut = ApplyTokens(TEFileSystem::ReadAllText(cppTplPath), request.ClassName, parentClass,
                                      includeHeader, request.ModuleName);
        if (!TEFileSystem::WriteAllText(sourcePath, cppOut))
        {
            outResult.ErrorMessage = "Failed to write source: " + sourcePath;
            return false;
        }
        outResult.SourcePath = sourcePath;
    }

    outResult.Success = true;
    return true;
}

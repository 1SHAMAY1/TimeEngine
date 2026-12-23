#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

struct ApiEntry
{
    TEString Scope;      // "tscript" or "cpp"
    TEString Category;   // "builtin", "event", "property", "class", "struct"
    TEString Name;
    TEString Signature;
    TEString SourcePath;
};

struct ApiQueryOptions
{
    TEString Scope = "all"; // "tscript", "cpp", "all"
    TEString Filter = "";
    bool AsJson = false;
};

class ApiInspector
{
public:
    static TEArray<ApiEntry> CollectTScriptApis();
    static TEArray<ApiEntry> CollectAssetApis();
    static TEArray<ApiEntry> CollectReflectionApis();
    static TEArray<ApiEntry> CollectCppApis(const TEString &engineRoot);
    static TEArray<ApiEntry> Query(const ApiQueryOptions &options, const TEString &engineRoot);
    static TEString InspectType(const TEString &typeName, bool asJson);

    static TEString FormatText(const TEArray<ApiEntry> &entries);
    static TEString FormatJson(const TEArray<ApiEntry> &entries);

private:
    static TEString EscapeJson(const TEString &input);
    static TEString ExtractIdentifierAfter(const TEString &line, const TEString &marker);
};

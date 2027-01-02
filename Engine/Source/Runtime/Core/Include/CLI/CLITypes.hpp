#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"

enum class ECLITargetApp : uint32
{
    None = 0,
    CLI = 1u << 0,
    Editor = 1u << 1,
    AssetHost = 1u << 2,
    Runtime = 1u << 3,
    All = 0xFFFFFFFFu
};

enum class ECLIFlagType : uint32
{
    Bool = 0,
    Int,
    Float,
    String,
    StringList
};

enum class ECLIExitCode : int32
{
    Ok = 0,
    InvalidArgs = 1,
    UnknownCommand = 2,
    MissingRequiredFlag = 3,
    ExecutionFailed = 4
};

struct CLIFlagDesc
{
    TEString LongName;
    TEString ShortName;
    TEString Description;
    TEString DefaultValue;
    ECLIFlagType Type = ECLIFlagType::Bool;
    uint32 TargetMask = TECast<uint32>(ECLITargetApp::All);
    bool Repeatable = false;
    bool Required = false;
};

struct CLIParsedArgs
{
    TEString Executable;
    TEString CommandName;
    TEArray<TEString> Positionals;
    TEMap<TEString, TEString> Values;
    TEMap<TEString, TEArray<TEString>> MultiValues;

    bool HasFlag(const TEString &name) const
    {
        return Values.Find(name) != nullptr || MultiValues.Find(name) != nullptr;
    }

    TEString GetString(const TEString &name, const TEString &defaultValue = "") const
    {
        const TEString *val = Values.Find(name);
        return val ? *val : defaultValue;
    }

    bool GetBool(const TEString &name, bool defaultValue = false) const
    {
        const TEString *val = Values.Find(name);
        if (!val)
            return defaultValue;
        if (*val == "true" || *val == "1" || *val == "yes" || *val == "on" || val->IsEmpty())
            return true;
        if (*val == "false" || *val == "0" || *val == "no" || *val == "off")
            return false;
        return defaultValue;
    }

    int32 GetInt(const TEString &name, int32 defaultValue = 0) const
    {
        const TEString *val = Values.Find(name);
        return val ? TECast<int32>(val->ToInt()) : defaultValue;
    }

    float32 GetFloat(const TEString &name, float32 defaultValue = 0.0f) const
    {
        const TEString *val = Values.Find(name);
        return val ? val->ToFloat() : defaultValue;
    }

    TEArray<TEString> GetList(const TEString &name) const
    {
        const TEArray<TEString> *list = MultiValues.Find(name);
        return list ? *list : TEArray<TEString>();
    }
};

using CLICommandFn = TEFunction<int32(const CLIParsedArgs &)>;

struct CLICommandDescriptor
{
    TEString Name;
    TEString Category = "General";
    TEString Summary;
    uint32 TargetMask = TECast<uint32>(ECLITargetApp::CLI);
    TEArray<CLIFlagDesc> Flags;
    CLICommandFn ExecuteFn;
};

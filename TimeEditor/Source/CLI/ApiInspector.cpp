#include "ApiInspector.hpp"
#include "AssetManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"

TEString ApiInspector::EscapeJson(const TEString &input)
{
    TEString out;
    out.reserve(input.size() + 8);
    for (size_t i = 0; i < input.size(); ++i)
    {
        char c = input[i];
        switch (c)
        {
        case '\"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    return out;
}

TEString ApiInspector::ExtractIdentifierAfter(const TEString &line, const TEString &marker)
{
    size_t pos = line.find(marker);
    if (pos == TEString::npos)
        return "";

    size_t start = pos + marker.size();
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t'))
        start++;

    size_t end = start;
    while (end < line.size())
    {
        char c = line[end];
        bool isIdent = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                       (c >= '0' && c <= '9') || c == '_';
        if (!isIdent)
            break;
        end++;
    }

    if (end <= start)
        return "";
    return line.substr(start, end - start);
}

TEArray<ApiEntry> ApiInspector::CollectTScriptApis()
{
    TEArray<ApiEntry> apis;
    const TEString src = "Engine/Source/Runtime/Scripting/Source/TScriptInterpreter.cpp";

    auto add = [&](const TEString &cat, const TEString &name, const TEString &sig)
    {
        ApiEntry e;
        e.Scope = "tscript";
        e.Category = cat;
        e.Name = name;
        e.Signature = sig;
        e.SourcePath = src;
        apis.push_back(e);
    };

    // Built-in functions
    add("builtin", "find_entity", "find_entity(tag_or_name) -> entity");
    add("builtin", "spawn", "spawn(template_or_name, [position]) -> entity");
    add("builtin", "destroy", "destroy(entity)");
    add("builtin", "destroy_self", "destroy_self()");
    add("builtin", "get_component", "get_component(component_name) -> component");

    // Event hooks
    add("event", "on_ready", "on_ready()");
    add("event", "on_update", "on_update(dt)");
    add("event", "on_collision", "on_collision(other)");
    add("event", "on_input", "on_input(bindings)");
    add("event", "on_action", "on_action(action_name, axis_value)");
    add("event", "on_timer", "on_timer(name)");
    add("event", "on_destroy", "on_destroy()");

    // Exposed entity/component properties
    add("property", "transform.position", "transform.position.{x,y,z} (vec2/vec3)");
    add("property", "transform.rotation", "transform.rotation");
    add("property", "transform.scale", "transform.scale.{x,y,z} (vec2/vec3)");
    add("property", "entity.id", "entity.id -> number");
    add("property", "entity.is_valid", "entity.is_valid -> bool");
    add("property", "entity.tag", "entity.tag -> string");

    return apis;
}

TEArray<ApiEntry> ApiInspector::CollectAssetApis()
{
    TEArray<ApiEntry> apis;
    const auto &registered = AssetManager::GetRegisteredAssetTypes();
    for (auto it = registered.begin(); it != registered.end(); ++it)
    {
        ApiEntry e;
        e.Scope = "asset";
        e.Category = "extension";
        e.Name = it->second.Extension;
        e.Signature = "Type: " + it->second.Type;
        e.SourcePath = it->second.IconPath;
        apis.push_back(e);
    }
    return apis;
}

TEArray<ApiEntry> ApiInspector::CollectReflectionApis()
{
    TEArray<ApiEntry> apis;
    const auto &classes = TEReflectionRegistry::Get().GetAllClasses();
    for (auto it = classes.begin(); it != classes.end(); ++it)
    {
        const TEClass &cls = it->second;
        ApiEntry clsEntry;
        clsEntry.Scope = "reflection";
        clsEntry.Category = "class";
        clsEntry.Name = cls.GetName();
        clsEntry.Signature = cls.GetParentName().empty() ? "class" : ("inherits " + cls.GetParentName());
        clsEntry.SourcePath = "TEReflectionRegistry";
        apis.push_back(clsEntry);

        const TEArray<TEProperty> &props = cls.GetProperties();
        for (size_t i = 0; i < props.size(); ++i)
        {
            ApiEntry propEntry;
            propEntry.Scope = "reflection";
            propEntry.Category = "property";
            propEntry.Name = cls.GetName() + "." + props[i].GetName();
            propEntry.Signature = props[i].GetTypeName();
            propEntry.SourcePath = "TEReflectionRegistry";
            apis.push_back(propEntry);
        }
    }

    const auto &funcs = TEReflectionRegistry::Get().GetAllFunctionDescs();
    for (size_t i = 0; i < funcs.Num(); ++i)
    {
        const TEFunctionDesc &fnDesc = funcs[i];
        if (fnDesc.FuncId == TE_INVALID_FUNC_ID || fnDesc.Name.IsEmpty())
            continue;
        ApiEntry fnEntry;
        fnEntry.Scope = "reflection";
        fnEntry.Category = fnDesc.IsNetRPC() ? "rpc" : "function";
        fnEntry.Name = fnDesc.Name;
        TEString retName = fnDesc.ReturnTypeId != TE_INVALID_TYPE_ID
                               ? TEReflectionRegistry::Get().GetTypeName(fnDesc.ReturnTypeId)
                               : TEString("auto");
        TEString sig = retName + " " + fnDesc.Name + "(";
        for (size_t p = 0; p < fnDesc.Params.Num(); ++p)
        {
            if (p > 0)
                sig += ", ";
            sig += fnDesc.Params[p].TypeId != TE_INVALID_TYPE_ID
                       ? TEReflectionRegistry::Get().GetTypeName(fnDesc.Params[p].TypeId)
                       : TEString("any");
        }
        sig += ")";
        fnEntry.Signature = sig;
        fnEntry.SourcePath = "TEReflectionRegistry";
        apis.push_back(fnEntry);
    }

    return apis;
}

TEArray<ApiEntry> ApiInspector::CollectCppApis(const TEString &engineRoot)
{
    TEArray<ApiEntry> apis;
    TEString engineSrc;
    if (!engineRoot.empty() && TEFileSystem::Exists(engineRoot / "Engine/Source"))
        engineSrc = engineRoot / "Engine/Source";
    else if (TEFileSystem::Exists("Engine/Source"))
        engineSrc = "Engine/Source";
    else
        return apis;

    TEArray<TEString> files = TEFileSystem::GetFiles(engineSrc, "", true);
    for (size_t i = 0; i < files.size(); ++i)
    {
        TEString path = files[i];
        TEString lower = path.ToLower();
        if (!lower.EndsWith(".hpp") && !lower.EndsWith(".h"))
            continue;
        if (!lower.Contains("/include/") && !lower.Contains("\\include\\"))
            continue;

        TEArray<TEString> lines = TEFileSystem::ReadAllText(path).Split('\n');
        for (size_t j = 0; j < lines.size(); ++j)
        {
            TEString line = lines[j].Trim();
            if (line.empty() || line.StartsWith("//") || line.StartsWith("/*") || line.StartsWith("*"))
                continue;
            if (!line.Contains("TE_API "))
                continue;

            TEString category;
            TEString name;
            if (line.Contains("class TE_API "))
            {
                category = "class";
                name = ExtractIdentifierAfter(line, "class TE_API ");
            }
            else if (line.Contains("struct TE_API "))
            {
                category = "struct";
                name = ExtractIdentifierAfter(line, "struct TE_API ");
            }

            if (name.empty())
                continue;

            // Skip forward declarations like "class TE_API Foo;"
            if (line.EndsWith(";"))
                continue;

            ApiEntry e;
            e.Scope = "cpp";
            e.Category = category;
            e.Name = name;
            e.Signature = line;
            e.SourcePath = path;
            apis.push_back(e);
        }
    }

    return apis;
}

TEArray<ApiEntry> ApiInspector::Query(const ApiQueryOptions &options, const TEString &engineRoot)
{
    TEArray<ApiEntry> combined;
    TEString scopeLower = options.Scope.ToLower();

    if (scopeLower == "all" || scopeLower == "tscript")
    {
        TEArray<ApiEntry> ts = CollectTScriptApis();
        for (size_t i = 0; i < ts.size(); ++i)
            combined.push_back(ts[i]);
    }

    if (scopeLower == "all" || scopeLower == "asset" || scopeLower == "assets")
    {
        TEArray<ApiEntry> assets = CollectAssetApis();
        for (size_t i = 0; i < assets.size(); ++i)
            combined.push_back(assets[i]);
    }

    if (scopeLower == "all" || scopeLower == "reflection")
    {
        TEArray<ApiEntry> refl = CollectReflectionApis();
        for (size_t i = 0; i < refl.size(); ++i)
            combined.push_back(refl[i]);
    }

    if (scopeLower == "all" || scopeLower == "cpp")
    {
        TEArray<ApiEntry> cpp = CollectCppApis(engineRoot);
        for (size_t i = 0; i < cpp.size(); ++i)
            combined.push_back(cpp[i]);
    }

    if (options.Filter.empty())
        return combined;

    TEString filterLower = options.Filter.ToLower();
    TEArray<ApiEntry> filtered;
    for (size_t i = 0; i < combined.size(); ++i)
    {
        const ApiEntry &e = combined[i];
        if (e.Name.ToLower().Contains(filterLower) ||
            e.Category.ToLower().Contains(filterLower) ||
            e.SourcePath.ToLower().Contains(filterLower))
        {
            filtered.push_back(e);
        }
    }
    return filtered;
}

TEString ApiInspector::FormatText(const TEArray<ApiEntry> &entries)
{
    TEString out;
    out += "Discovered " + TEString::FromInt(static_cast<int>(entries.size())) + " API entries:\n";
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const ApiEntry &e = entries[i];
        out += "  [" + e.Scope + ":" + e.Category + "] " + e.Name;
        if (!e.Signature.empty() && e.Scope == "tscript")
            out += "  -- " + e.Signature;
        out += "  (" + e.SourcePath + ")\n";
    }
    return out;
}

TEString ApiInspector::FormatJson(const TEArray<ApiEntry> &entries)
{
    TEString out = "{\n  \"count\": " + TEString::FromInt(static_cast<int>(entries.size())) +
                   ",\n  \"apis\": [\n";
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const ApiEntry &e = entries[i];
        out += "    {\"scope\": \"" + EscapeJson(e.Scope) +
               "\", \"category\": \"" + EscapeJson(e.Category) +
               "\", \"name\": \"" + EscapeJson(e.Name) +
               "\", \"signature\": \"" + EscapeJson(e.Signature) +
               "\", \"source\": \"" + EscapeJson(e.SourcePath) + "\"}";
        if (i + 1 < entries.size())
            out += ",";
        out += "\n";
    }
    out += "  ]\n}";
    return out;
}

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
        case '\"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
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
        bool isIdent = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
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
    add("builtin", "get_component", "get_component(component_name, [entity]) -> value");
    add("builtin", "add_component", "add_component(component_name, [entity]) -> bool");
    add("builtin", "has_component", "has_component(component_name, [entity]) -> bool");
    add("builtin", "remove_component", "remove_component(component_name, [entity]) -> bool");
    add("builtin", "get_parent", "get_parent([entity]) -> entity");
    add("builtin", "get_child", "get_child(name, [entity]) -> entity");
    add("builtin", "get_child_count", "get_child_count([entity]) -> number");
    add("builtin", "get_child_at", "get_child_at(index, [entity]) -> entity");
    add("builtin", "get_component_prop", "get_component_prop(comp_name, prop_name, [entity]) -> value");
    add("builtin", "set_component_prop", "set_component_prop(comp_name, prop_name, value, [entity]) -> bool");
    add("builtin", "instantiate_subscene", "instantiate_subscene(path, [position]) -> entity");
    add("builtin", "broadcast_message", "broadcast_message(topic, ...)");
    add("builtin", "get_message_field", "get_message_field(field_name) -> value");
    add("builtin", "get_message_count", "get_message_count(topic) -> number");
    add("builtin", "lerp_float", "lerp_float(a, b, t) -> number");
    add("builtin", "smoothstep", "smoothstep(edge0, edge1, x) -> number");
    add("builtin", "IsA", "IsA(type_name) -> bool");
    add("builtin", "Cast", "Cast(obj, type_name) -> obj");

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
    const auto &registered = AssetTypeRegistry::Get().GetAllTypes();
    for (auto it = registered.begin(); it != registered.end(); ++it)
    {
        ApiEntry e;
        e.Scope = "asset";
        e.Category = "type";
        e.Name = it->second.TypeName;
        e.Signature = "Owner: " + it->second.OwnerModule;
#if !defined(TE_DIST)
        e.SourcePath = it->second.DefaultIconPath;
#endif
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
        if (e.Name.ToLower().Contains(filterLower) || e.Category.ToLower().Contains(filterLower) ||
            e.SourcePath.ToLower().Contains(filterLower))
        {
            filtered.push_back(e);
        }
    }
    return filtered;
}

TEString ApiInspector::InspectType(const TEString &typeName, bool asJson)
{
    const auto &classes = TEReflectionRegistry::Get().GetAllClasses();
    const TEClass *foundClass = nullptr;
    for (auto it = classes.begin(); it != classes.end(); ++it)
    {
        if (it->second.GetName() == typeName)
        {
            foundClass = &it->second;
            break;
        }
    }

    if (!foundClass)
    {
        if (asJson)
            return "{\"found\": false, \"type\": \"" + EscapeJson(typeName) + "\"}";
        return "Type not found in TEReflectionRegistry: " + typeName + "\n";
    }

    const TEArray<TEProperty> &props = foundClass->GetProperties();
    if (asJson)
    {
        TEString out = "{\n  \"found\": true,\n  \"name\": \"" + EscapeJson(foundClass->GetName()) +
                       "\",\n  \"parent\": \"" + EscapeJson(foundClass->GetParentName()) + "\",\n  \"properties\": [\n";
        for (size_t i = 0; i < props.size(); ++i)
        {
            out += "    {\"name\": \"" + EscapeJson(props[i].GetName()) + "\", \"type\": \"" +
                   EscapeJson(props[i].GetTypeName()) + "\"}";
            if (i + 1 < props.size())
                out += ",";
            out += "\n";
        }
        out += "  ]\n}";
        return out;
    }

    TEString out = "Type: " + foundClass->GetName();
    if (!foundClass->GetParentName().empty())
        out += " (inherits " + foundClass->GetParentName() + ")";
    out += "\nProperties (" + TEString::FromInt(static_cast<int>(props.size())) + "):\n";
    for (size_t i = 0; i < props.size(); ++i)
        out += "  - " + props[i].GetName() + " : " + props[i].GetTypeName() + "\n";
    return out;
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
    TEString out = "{\n  \"count\": " + TEString::FromInt(static_cast<int>(entries.size())) + ",\n  \"apis\": [\n";
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const ApiEntry &e = entries[i];
        out += "    {\"scope\": \"" + EscapeJson(e.Scope) + "\", \"category\": \"" + EscapeJson(e.Category) +
               "\", \"name\": \"" + EscapeJson(e.Name) + "\", \"signature\": \"" + EscapeJson(e.Signature) +
               "\", \"source\": \"" + EscapeJson(e.SourcePath) + "\"}";
        if (i + 1 < entries.size())
            out += ",";
        out += "\n";
    }
    out += "  ]\n}";
    return out;
}

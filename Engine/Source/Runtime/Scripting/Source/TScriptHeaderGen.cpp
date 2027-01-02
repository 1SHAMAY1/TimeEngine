#include "PreRequisites.h"
#include "TScriptHeaderGen.hpp"
#include "AssetManager.hpp"
#include "TScriptAsset.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
static bool IsDualViewHeaderGenAssetType(const TEString &typeName)
{
    static const char *kTypes[] = {"TScript",          "UIAsset",        "Player",
                                   "PlayerController", "MovementMode",   "GameManager",
                                   "Material",         "MaterialModule", "AnimationStateMachine",
                                   "ParticleFX",       "ParticleModule", "PCGAsset",
                                   "PCGModule",        "SoundSynth",     "SoundScore",
                                   "SoundModule"};
    for (const char *t : kTypes)
    {
        if (typeName.Equals(t, ESearchCase::IgnoreCase))
            return true;
    }
    return false;
}

static TEString SanitizeCppIdentifier(const TEString &raw)
{
    TEString out;
    for (size_t i = 0; i < raw.Length(); ++i)
    {
        const char ch = raw[i];
        const bool isAlphaNum =
            (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
        out += isAlphaNum ? ch : '_';
    }
    if (out.IsEmpty())
        return "ScriptHandlers";
    const char first = out[0];
    if (first >= '0' && first <= '9')
        out = "S_" + out;
    return out;
}

static bool HasTypedReturn(const TEString &returnType)
{
    return !returnType.IsEmpty() && !returnType.Equals("Void", ESearchCase::IgnoreCase);
}

static void EmitPropertyAccessors(TEString &out, const TEString &ownerClassName, const TEString &propName,
                                  const TEString &propType, TEContainerKind container, bool isStatic, bool isReadOnly)
{
    const TEString cppType = TScriptHeaderGen::MapTypeToCpp(propType, container);
    const uint64_t nameHash = TScriptHeaderGen::HashContent(propName);
    out += "    static constexpr uint64_t kHash_" + propName + " = " + TEString::FromUInt64(nameHash) + "ULL;\n";
    if (isStatic && !ownerClassName.IsEmpty())
    {
        out += "    static " + cppType + " Get_" + propName + "()\n    {\n";
        out += "        if (const TEClass *c = TEReflectionRegistry::Get().FindClass(\"" + ownerClassName + "\"))\n";
        out += "            if (const TEProperty *p = c->FindProperty(\"" + propName + "\"))\n            {\n";
        out += "                TScriptValue v;\n";
        out += "                if (p->ReadAt(nullptr, v))\n";
        out += "                    return TEValueConverter<" + cppType + ">::FromValue(v);\n";
        out += "            }\n";
        out += "        return " + cppType + "{};\n    }\n";
        if (!isReadOnly)
        {
            out += "    static void Set_" + propName + "(const " + cppType + " &v)\n    {\n";
            out +=
                "        if (const TEClass *c = TEReflectionRegistry::Get().FindClass(\"" + ownerClassName + "\"))\n";
            out += "            if (const TEProperty *p = c->FindProperty(\"" + propName + "\"))\n            {\n";
            out += "                const TScriptValue sv = TEValueConverter<" + cppType + ">::ToValue(v);\n";
            out += "                p->WriteAt(nullptr, sv);\n";
            out += "            }\n";
            out += "    }\n";
        }
    }
    else
    {
        out += "    " + cppType + " Get_" + propName + "() const { return TEValueConverter<" + cppType +
               ">::FromValue(m_Inst->GetPropertyValue(\"" + propName + "\")); }\n";
        if (!isReadOnly)
        {
            out += "    void Set_" + propName + "(const " + cppType + " &v) { m_Inst->SetPropertyValue(\"" + propName +
                   "\", TEValueConverter<" + cppType + ">::ToValue(v)); }\n";
        }
    }
}

static void EmitFunctionThunk(TEString &out, const TEString &ownerClassName, const EventFuncNode &evt)
{
    const uint64_t fnHash = TScriptHeaderGen::HashContent(evt.eventName);
    if (!evt.spec.Tooltip.IsEmpty())
        out += "    /// " + evt.spec.Tooltip + "\n";
    out += "    static constexpr uint64_t kHash_" + evt.eventName + " = " + TEString::FromUInt64(fnHash) + "ULL;\n";
    if (evt.spec.ExecFlags != TEFuncExec_None)
        out += "    static constexpr uint8_t kExecFlags_" + evt.eventName + " = " +
               TEString::FromInt(evt.spec.ExecFlags) + ";\n";
    if (evt.spec.Net.Bits != 0)
        out += "    static constexpr uint8_t kNetBits_" + evt.eventName + " = " + TEString::FromInt(evt.spec.Net.Bits) +
               ";\n";

    const bool typedRet = HasTypedReturn(evt.returnType);
    const TEString retCppType = typedRet ? TScriptHeaderGen::MapTypeToCpp(evt.returnType) : TEString("TScriptValue");
    if (evt.isStatic && !ownerClassName.IsEmpty())
    {
        out += "    static " + retCppType + " Call_" + evt.eventName + "(TESpan<const TScriptValue> args = {}) { ";
        if (typedRet)
        {
            out += "return TEValueConverter<" + retCppType +
                   ">::FromValue(TEReflectionRegistry::Get().CallUnifiedFunction(\"" + ownerClassName + "." +
                   evt.eventName + "\", args)); }\n";
        }
        else
        {
            out += "return TEReflectionRegistry::Get().CallUnifiedFunction(\"" + ownerClassName + "." + evt.eventName +
                   "\", args); }\n";
        }
    }
    else
    {
        out += "    " + retCppType + " Call_" + evt.eventName + "(TESpan<const TScriptValue> args = {}) { ";
        if (typedRet)
        {
            out += "return TEValueConverter<" + retCppType + ">::FromValue(m_Inst->CallFunction(\"" + evt.eventName +
                   "\", args)); }\n";
        }
        else
        {
            out += "return m_Inst->CallFunction(\"" + evt.eventName + "\", args); }\n";
        }
    }
}
} // namespace

uint64_t TScriptHeaderGen::HashContent(const TEString &content)
{
    uint64_t hash = 14695981039346656037ULL;
    const char *data = content.c_str();
    const size_t len = content.Length();
    for (size_t i = 0; i < len; ++i)
    {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(data[i]));
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool TScriptHeaderGen::WriteIfChanged(const TEString &path, const TEString &content)
{
    if (TEFileSystem::Exists(path))
    {
        TEString existing = TEFileSystem::ReadAllText(path);
        if (HashContent(existing) == HashContent(content) && existing == content)
            return true;
    }
    return TEFileSystem::WriteAllText(path, content);
}

TEString TScriptHeaderGen::MapTypeToCpp(const TEString &typeName, TEContainerKind container)
{
    if (container == TEContainerKind::Map)
    {
        const int32 comma = typeName.Find(",");
        if (comma != -1)
        {
            const TEString keyType = MapTypeToCpp(typeName.Left(static_cast<size_t>(comma)).Trim());
            const TEString valType = MapTypeToCpp(typeName.Mid(static_cast<size_t>(comma + 1)).Trim());
            return "TEMap<" + keyType + ", " + valType + ">";
        }
        return "TEMap<TEString, " + MapTypeToCpp(typeName, TEContainerKind::Single) + ">";
    }

    TEString base;
    if (typeName.Equals("Int", ESearchCase::IgnoreCase) || typeName.Equals("int32", ESearchCase::IgnoreCase))
        base = "int32_t";
    else if (typeName.Equals("Int64", ESearchCase::IgnoreCase))
        base = "int64_t";
    else if (typeName.Equals("UInt", ESearchCase::IgnoreCase) || typeName.Equals("uint32", ESearchCase::IgnoreCase))
        base = "uint32_t";
    else if (typeName.Equals("UInt64", ESearchCase::IgnoreCase) || typeName.Equals("uint64", ESearchCase::IgnoreCase))
        base = "uint64_t";
    else if (typeName.Equals("Float", ESearchCase::IgnoreCase) || typeName.Equals("float32", ESearchCase::IgnoreCase))
        base = "float";
    else if (typeName.Equals("Double", ESearchCase::IgnoreCase) || typeName.Equals("float64", ESearchCase::IgnoreCase))
        base = "double";
    else if (typeName.Equals("Bool", ESearchCase::IgnoreCase))
        base = "bool";
    else if (typeName.Equals("String", ESearchCase::IgnoreCase) || typeName.Equals("TEString", ESearchCase::IgnoreCase))
        base = "TEString";
    else if (typeName.Equals("Vector2", ESearchCase::IgnoreCase) || typeName.Equals("Vec2", ESearchCase::IgnoreCase) ||
             typeName.Equals("TEVector2", ESearchCase::IgnoreCase))
        base = "TEVector2";
    else if (typeName.Equals("Vector3", ESearchCase::IgnoreCase) || typeName.Equals("Vec3", ESearchCase::IgnoreCase) ||
             typeName.Equals("Vector", ESearchCase::IgnoreCase) || typeName.Equals("TEVector", ESearchCase::IgnoreCase))
        base = "TEVector";
    else if (typeName.Equals("Vector4", ESearchCase::IgnoreCase) || typeName.Equals("Vec4", ESearchCase::IgnoreCase) ||
             typeName.Equals("TEVector4", ESearchCase::IgnoreCase))
        base = "TEVector4";
    else if (typeName.Equals("Color", ESearchCase::IgnoreCase) || typeName.Equals("TEColor", ESearchCase::IgnoreCase))
        base = "TEColor";
    else if (typeName.Equals("Entity", ESearchCase::IgnoreCase))
        base = "uint64_t";
    else if (typeName.Equals("ObjectRef", ESearchCase::IgnoreCase))
        base = "void *";
    else if (TEReflectionRegistry::Get().FindAssetType(typeName) != nullptr)
        base = "AssetHandle";
    else
        base = typeName;

    if (container == TEContainerKind::Array)
        return "TEArray<" + base + ">";
    if (container == TEContainerKind::Set)
        return "TESet<" + base + ">";
    return base;
}

bool TScriptHeaderGen::GenerateForEnum(const TEReflectedEnum &en, const TEString &outputHeaderPath)
{
    TEString out;
    out += "#pragma once\n// Auto-generated by TScriptHeaderGen — do not edit manually.\n";
    out += "#include \"EngineTypes/EngineTypes.hpp\"\n\n";
    out += "enum class " + en.Name + " : int64_t\n{\n";
    for (size_t i = 0; i < en.Entries.Num(); ++i)
    {
        out += "    " + en.Entries[i].Name + " = " + TEString::FromInt64(en.Entries[i].Value);
        if (i + 1 < en.Entries.Num())
            out += ",";
        out += "\n";
    }
    out += "};\n";
    return WriteIfChanged(outputHeaderPath, out);
}

bool TScriptHeaderGen::GenerateForStruct(const TEStruct &st, const TEString &outputHeaderPath)
{
    TEString out;
    out += "#pragma once\n// Auto-generated by TScriptHeaderGen — do not edit manually.\n";
    out += "#include \"EngineTypes/EngineTypes.hpp\"\n";
    out += "#include \"MathUtils.hpp\"\n";
    out += "#include \"TEColor.hpp\"\n";
    out += "#include \"AssetWorld.hpp\"\n\n";
    out += "struct " + st.Name;
    if (!st.ParentName.IsEmpty())
        out += " : public " + st.ParentName;
    out += "\n{\n";
    for (size_t i = 0; i < st.Properties.Num(); ++i)
    {
        const TEProperty &p = st.Properties[i];
        out += "    " + MapTypeToCpp(p.GetTypeName(), p.GetContainerKind()) + " " + p.GetName() + "{};\n";
    }
    out += "};\n";
    return WriteIfChanged(outputHeaderPath, out);
}

bool TScriptHeaderGen::GenerateForProgram(const TScriptProgram &program, const TEString &outputHeaderPath)
{
    TEString out;
    out += "#pragma once\n// Auto-generated by TScriptHeaderGen — do not edit manually.\n";
    out += "#include \"TScriptInstance.hpp\"\n";
    out += "#include \"Reflection/TEReflection.hpp\"\n\n";

    for (size_t i = 0; i < program.enums.Num(); ++i)
    {
        const auto &en = program.enums[i];
        if (!en)
            continue;
        out += "enum class " + en->enumName + " : int64_t\n{\n";
        for (size_t j = 0; j < en->entries.Num(); ++j)
        {
            out += "    " + en->entries[j].name + " = " + TEString::FromInt64(en->entries[j].value);
            if (j + 1 < en->entries.Num())
                out += ",";
            out += "\n";
        }
        out += "};\n\n";
    }

    for (size_t i = 0; i < program.structs.Num(); ++i)
    {
        const auto &st = program.structs[i];
        if (!st)
            continue;
        out += "struct " + st->structName + "\n{\n";
        for (size_t j = 0; j < st->fields.Num(); ++j)
        {
            out +=
                "    " + MapTypeToCpp(st->fields[j].type, st->fields[j].container) + " " + st->fields[j].name + "{};\n";
        }
        out += "};\n\n";
    }

    // Flat True-ECS top-level handlers and properties
    bool hasTopLevelDecls = false;
    for (size_t i = 0; i < program.topLevel.Num(); ++i)
    {
        const auto &stmt = program.topLevel[i];
        if (stmt && (stmt->type == ASTNodeType::EventFunc || stmt->type == ASTNodeType::VarDecl ||
                     stmt->type == ASTNodeType::PropertyDecl))
        {
            hasTopLevelDecls = true;
            break;
        }
    }
    if (hasTopLevelDecls)
    {
        TEString stem = outputHeaderPath.GetStem();
        const int32 genSuffix = stem.Find(".generated");
        if (genSuffix != -1)
            stem = stem.Left(static_cast<size_t>(genSuffix));
        const TEString viewName = SanitizeCppIdentifier(stem) + "HandlersView";
        out += "class " + viewName + "\n{\npublic:\n";
        out += "    explicit " + viewName + "(TScriptInstance &inst) : m_Inst(&inst) {}\n\n";
        for (size_t i = 0; i < program.topLevel.Num(); ++i)
        {
            const auto &stmt = program.topLevel[i];
            if (!stmt)
                continue;
            if (stmt->type == ASTNodeType::PropertyDecl)
            {
                auto prop = StaticCastRef<PropertyDeclNode>(stmt);
                EmitPropertyAccessors(out, "", prop->name, prop->type, TEContainerKind::Single, false,
                                      prop->isReadOnly);
            }
            else if (stmt->type == ASTNodeType::VarDecl)
            {
                auto varDecl = StaticCastRef<VarDeclNode>(stmt);
                EmitPropertyAccessors(out, "", varDecl->name, varDecl->type.IsEmpty() ? "Float" : varDecl->type,
                                      TEContainerKind::Single, false, false);
            }
            else if (stmt->type == ASTNodeType::EventFunc)
            {
                auto evt = StaticCastRef<EventFuncNode>(stmt);
                EmitFunctionThunk(out, "", *evt);
            }
        }
        out += "\nprivate:\n    TScriptInstance *m_Inst = nullptr;\n};\n\n";
    }

    for (size_t i = 0; i < program.classes.Num(); ++i)
    {
        const auto &cls = program.classes[i];
        if (!cls)
            continue;
        TEString viewName = cls->className + "View";
        out += "class " + viewName + "\n{\npublic:\n";
        out += "    explicit " + viewName + "(TScriptInstance &inst) : m_Inst(&inst) {}\n\n";
        out += "    static TEOption<" + viewName + "> Cast(TScriptInstance &inst)\n    {\n";
        out += "        if (inst.IsA(\"" + cls->className + "\"))\n";
        out += "            return " + viewName + "(inst);\n";
        out += "        return TEOption<" + viewName + ">();\n    }\n\n";
        out += "    bool IsValid() const { return m_Inst && m_Inst->IsA(\"" + cls->className + "\"); }\n\n";

        for (size_t m = 0; m < cls->members.Num(); ++m)
        {
            const auto &member = cls->members[m];
            if (!member)
                continue;

            if (member->type == ASTNodeType::PropertyDecl)
            {
                auto prop = StaticCastRef<PropertyDeclNode>(member);
                EmitPropertyAccessors(out, cls->className, prop->name, prop->type, TEContainerKind::Single,
                                      prop->isStatic, prop->isReadOnly);
            }
            else if (member->type == ASTNodeType::VarDecl)
            {
                auto varDecl = StaticCastRef<VarDeclNode>(member);
                EmitPropertyAccessors(out, cls->className, varDecl->name,
                                      varDecl->type.IsEmpty() ? "Float" : varDecl->type, TEContainerKind::Single,
                                      varDecl->isStatic, false);
            }
            else if (member->type == ASTNodeType::EventFunc)
            {
                auto evt = StaticCastRef<EventFuncNode>(member);
                EmitFunctionThunk(out, cls->className, *evt);
            }
        }

        out += "\nprivate:\n    TScriptInstance *m_Inst = nullptr;\n};\n\n";
    }

    return WriteIfChanged(outputHeaderPath, out);
}

bool TScriptHeaderGen::GenerateIndexHeader(const TEArray<TEString> &generatedHeaderNames,
                                           const TEString &indexHeaderPath)
{
    TEString out;
    out += "#pragma once\n// Auto-generated index by TScriptHeaderGen — do not edit manually.\n";
    for (size_t i = 0; i < generatedHeaderNames.Num(); ++i)
    {
        if (!generatedHeaderNames[i].IsEmpty())
            out += "#include \"" + generatedHeaderNames[i] + "\"\n";
    }
    return WriteIfChanged(indexHeaderPath, out);
}

bool TScriptHeaderGen::GenerateForDirectory(const TEString &scriptsDir, const TEString &outputDir,
                                            TEArray<TEString> *outGeneratedHeaders)
{
    if (scriptsDir.IsEmpty() || outputDir.IsEmpty() || !TEFileSystem::Exists(scriptsDir))
        return false;

    TEFileSystem::CreateDirectories(outputDir);
    TEArray<TEString> candidateFiles = TEFileSystem::GetFiles(scriptsDir, ".teasset", true);
    TEArray<TEString> scriptFiles;
    for (size_t i = 0; i < candidateFiles.Num(); ++i)
    {
        const TEString line1Type = AssetManager::ParseTeAssetLine1Type(candidateFiles[i]);
        if (IsDualViewHeaderGenAssetType(line1Type))
            scriptFiles.Add(candidateFiles[i]);
    }

    TEArray<TEString> headerNames;
    bool allOk = true;
    for (size_t i = 0; i < scriptFiles.Num(); ++i)
    {
        const TEString &scriptPath = scriptFiles[i];
        const TEString raw = TEFileSystem::ReadAllText(scriptPath);
        const TEString stripped = TScriptAsset::StripEditorSections(raw);
        if (stripped.IsEmpty())
            continue;

        TScriptProgram program;
        if (!TScriptParser::ValidateSource(stripped, nullptr, &program))
        {
            allOk = false;
            continue;
        }

        const TEString baseName = scriptPath.GetStem();
        const TEString headerFileName = baseName + ".generated.hpp";
        const TEString outPath = outputDir / headerFileName;
        if (GenerateForProgram(program, outPath))
        {
            headerNames.Add(headerFileName);
            if (outGeneratedHeaders)
                outGeneratedHeaders->Add(outPath);
        }
        else
        {
            allOk = false;
        }
    }

    if (!GenerateIndexHeader(headerNames, outputDir / "GeneratedIndex.hpp"))
        allOk = false;

    return allOk;
}

#include "PreRequisites.h"
#include "TScriptReflectionSync.hpp"

void TScriptReflectionSync::RegisterProgram(const TScriptProgram &program, const TEString &assetPath)
{
    auto &reg = TEReflectionRegistry::Get();
    if (!assetPath.IsEmpty())
        reg.UnregisterTypesBySourcePath(assetPath);

    for (size_t i = 0; i < program.enums.Num(); ++i)
    {
        const auto &enNode = program.enums[i];
        if (!enNode || enNode->enumName.IsEmpty())
            continue;

        TEReflectedEnum en(enNode->enumName, TETypeSource::TScript, assetPath);
        en.IsBitmask = enNode->isBitmask;
        for (size_t j = 0; j < enNode->entries.Num(); ++j)
        {
            en.AddEntry(enNode->entries[j].name, enNode->entries[j].value, enNode->entries[j].name);
        }
        reg.RegisterEnum(en);
    }

    for (size_t i = 0; i < program.structs.Num(); ++i)
    {
        const auto &stNode = program.structs[i];
        if (!stNode || stNode->structName.IsEmpty())
            continue;

        TEStruct st(stNode->structName, stNode->parentName, 0, TETypeSource::TScript, assetPath);
        for (size_t j = 0; j < stNode->fields.Num(); ++j)
        {
            const StructFieldDecl &f = stNode->fields[j];
            st.AddProperty(TEProperty(f.name, f.type, 0, 0, nullptr, nullptr, f.container, f.defaultValue));
        }
        reg.RegisterStruct(st);
    }

    for (size_t i = 0; i < program.classes.Num(); ++i)
    {
        const auto &clsNode = program.classes[i];
        if (!clsNode || clsNode->className.IsEmpty())
            continue;

        TEString parent = clsNode->baseClasses.Num() > 0 ? clsNode->baseClasses[0] : "";
        TEClass cls(clsNode->className, parent, 0, nullptr, TETypeSource::TScript, assetPath);

        ScriptAccessModifier currentAccess = ScriptAccessModifier::Public;
        for (size_t m = 0; m < clsNode->members.Num(); ++m)
        {
            const auto &member = clsNode->members[m];
            if (!member)
                continue;
            if (member->type == ASTNodeType::AccessModifier)
            {
                currentAccess = StaticCastRef<AccessModifierNode>(member)->modifier;
                continue;
            }

            TEAccessLevel accessLevel = TEAccessLevel::Public;
            if (currentAccess == ScriptAccessModifier::Protected)
                accessLevel = TEAccessLevel::Protected;
            else if (currentAccess == ScriptAccessModifier::Private)
                accessLevel = TEAccessLevel::Private;

            if (member->type == ASTNodeType::PropertyDecl)
            {
                auto prop = StaticCastRef<PropertyDeclNode>(member);
                TEProperty teProp(prop->name, prop->type, 0, 0);
                teProp.SetModifiers(TEMemberModifiers(accessLevel, prop->isStatic));
                if (prop->isReadOnly)
                    teProp.SetEditability(TEPropertyEditability::ReadOnly);
                cls.AddProperty(teProp);
            }
            else if (member->type == ASTNodeType::VarDecl)
            {
                auto varDecl = StaticCastRef<VarDeclNode>(member);
                TEString typeName = varDecl->type.IsEmpty() ? "Float" : varDecl->type;
                TEProperty teProp(varDecl->name, typeName, 0, 0);
                teProp.SetModifiers(TEMemberModifiers(accessLevel, varDecl->isStatic));
                cls.AddProperty(teProp);
            }
            else if (member->type == ASTNodeType::EventFunc)
            {
                auto evt = StaticCastRef<EventFuncNode>(member);
                TEFunctionDesc methodDesc;
                methodDesc.Name = evt->eventName;
                methodDesc.DisplayName = evt->eventName;
                methodDesc.Flags = TEFunc_ScriptCallable;
                methodDesc.ApplySpec(evt->spec, TEMemberModifiers(accessLevel, evt->isStatic));
                cls.AddMethod(methodDesc);
            }
        }
        reg.RegisterType(cls);
    }
}

void TScriptReflectionSync::UnregisterAsset(const TEString &assetPath)
{
    if (!assetPath.IsEmpty())
        TEReflectionRegistry::Get().UnregisterTypesBySourcePath(assetPath);
}

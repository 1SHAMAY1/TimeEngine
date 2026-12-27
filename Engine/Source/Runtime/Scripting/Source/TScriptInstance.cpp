#include "PreRequisites.h"
#include "TScriptInstance.hpp"
#include "AssetManager.hpp"
#include "TScriptAsset.hpp"
#include "Scene.hpp"

void TScriptInstance::LoadFromAsset(const TScriptAsset &asset)
{
    Interpreter.LoadProgram(asset.CachedAST);
    for (const auto &kv : asset.DefaultVariables)
        Interpreter.SetPropertyValue(kv.first, kv.second);
}

void TScriptInstance::Init(uint64_t entityID, TERef<Scene> scene)
{
    if (ScriptHandle == 0)
        return;

    auto asset = AssetManager::GetAsset<TScriptAsset>(ScriptHandle);
    if (asset)
    {
        if (!asset->ASTValid)
        {
            asset->Recompile();
        }
        if (asset->ASTValid)
        {
            LoadFromAsset(*asset);
            Interpreter.BindEntity(entityID, scene);
        }
    }
}

void TScriptInstance::DispatchReady()
{
    if (Enabled)
        Interpreter.DispatchReady();
}

void TScriptInstance::DispatchUpdate(float dt)
{
    if (Enabled)
        Interpreter.DispatchUpdate(dt);
}

void TScriptInstance::DispatchCollision(uint64_t otherEntityID)
{
    if (Enabled)
        Interpreter.DispatchCollision(otherEntityID);
}

void TScriptInstance::DispatchInput(const TEArray<InputActionBinding> &bindings)
{
    if (Enabled)
        Interpreter.DispatchInput(bindings);
}

void TScriptInstance::DispatchAction(const TEString &actionName, float axisValue)
{
    if (Enabled)
        Interpreter.DispatchAction(actionName, axisValue);
}

void TScriptInstance::DispatchTimer(const TEString &name)
{
    if (Enabled)
        Interpreter.DispatchTimer(name);
}

void TScriptInstance::DispatchDestroy()
{
    if (Enabled)
        Interpreter.DispatchDestroy();
}

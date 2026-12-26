#include "PreRequisites.h"
#include "GameManager.hpp"
#include "2DPlayerController.hpp"
#include "ComponentRegistry.hpp"
#include "PlayerMovementComponent2D.hpp"
#include "ProjectileMovementComponent.hpp"
#include "RotationComponent.hpp"
#include "InputComponent.hpp"
#include "InputSystem.hpp"
#include "Input.hpp"
#include "TScriptMacros.hpp"
#include "Utils/TEFileSystem.hpp"

#include "PlayerCameraComponent.hpp"

namespace
{
struct ControllerScriptState
{
    uint64_t ControlledEntityID = 0;
    bool InputEnabled = true;
    bool LookAtCursor = false;
    TERef<InputMappingContext> ActiveContext;
    TEMap<TEString, TERef<InputMappingContext>> LoadedContexts;
};

ControllerScriptState &GetControllerScriptState()
{
    static ControllerScriptState s_State;
    return s_State;
}

TERef<InputMappingContext> LoadOrGetMappingContext(const TEString &path)
{
    if (path.IsEmpty())
        return nullptr;
    auto &state = GetControllerScriptState();
    auto it = state.LoadedContexts.find(path);
    if (it != state.LoadedContexts.end())
        return it->second;
    if (!TEFileSystem::Exists(path))
        return nullptr;
    auto imc = CreateRef<InputMappingContext>();
    if (imc->LoadFromFile(path))
    {
        state.LoadedContexts[path] = imc;
        return imc;
    }
    return nullptr;
}

float EvaluateContextAction(const TERef<InputMappingContext> &imc, const TEString &actionName)
{
    if (!imc)
        return 0.0f;
    for (const auto &m : imc->Mappings)
    {
        if (m.Action.Name != actionName)
            continue;
        return InputSystem::EvaluateMapping(m);
    }
    return 0.0f;
}
} // namespace

GameManager &GameManager::Get()
{
    static GameManager instance;
    return instance;
}

void GameManager::RegisterGameplayComponents()
{
    // Gameplay components are registered automatically via TE_CLASS(Component) and TEHT.
}

void GameManager::Init() { RegisterGameplayComponents(); }

void GameManager::Update(float dt) { InputSystem::Get().Update(dt); }

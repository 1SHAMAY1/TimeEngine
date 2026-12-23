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
            float rawValue = 0.0f;
            if (m.BindingType == EInputBindingType::Keyboard)
                rawValue = Input::IsKeyPressed(static_cast<KeyCode>(m.Code)) ? 1.0f : 0.0f;
            else if (m.BindingType == EInputBindingType::MouseButton)
                rawValue = Input::GetMouseButtonDown(m.Code) ? 1.0f : 0.0f;
            else if (m.BindingType == EInputBindingType::MouseAxis)
            {
                if (m.Code == 0)
                    rawValue = Input::GetMouseX();
                else if (m.Code == 1)
                    rawValue = Input::GetMouseY();
                else if (m.Code == 2)
                    rawValue = Input::GetMouseScrollDelta().y;
            }
            if (Abs(rawValue) < m.Modifier.Deadzone)
                rawValue = 0.0f;
            if (m.Modifier.ScaleNegate)
                rawValue = -rawValue;
            return rawValue * m.Modifier.Multiplier;
        }
        return 0.0f;
    }
}

GameManager &GameManager::Get()
{
    static GameManager instance;
    return instance;
}

void GameManager::RegisterGameplayComponents()
{
    auto &registry = ComponentRegistry::Get();
    registry.RegisterComponent<PlayerMovementComponent2D>("PlayerMovementComponent2D", "Player Movement 2D Component");
    registry.RegisterComponent<ProjectileMovementComponent>("ProjectileMovementComponent",
                                                            "Projectile Movement Component");
    registry.RegisterComponent<RotationComponent>("RotationComponent", "Rotation Component");
    registry.RegisterComponent<PlayerCameraComponent>("PlayerCameraComponent", "Player Dedicated Camera Component");
    registry.RegisterComponent<InputComponent>("InputComponent", "Input Component");
    registry.RegisterComponent<PlayerController2D>("PlayerController2D", "2D Player Controller");
    registry.RegisterComponent<PlayerStartComponent>("PlayerStartComponent", "Player Start Component");
}

void GameManager::Init() { RegisterGameplayComponents(); }

void GameManager::Update(float dt) { InputSystem::Get().Update(dt); }

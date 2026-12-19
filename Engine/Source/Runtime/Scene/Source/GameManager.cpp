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

TE_FUNCTION_LAMBDA("Controller.Possess", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    uint64_t entityID = args[0].AsEntity().entityID;
    if (entityID == 0)
        entityID = static_cast<uint64_t>(args[0].AsNumber());
    GetControllerScriptState().ControlledEntityID = entityID;
    return TScriptValue::Bool(entityID != 0);
});

TE_FUNCTION_LAMBDA("Controller.Unpossess", [](const TEArray<TScriptValue> &) -> TScriptValue {
    if (auto *ctrl = GameManager::Get().GetActiveController())
        ctrl->Unpossess();
    GetControllerScriptState().ControlledEntityID = 0;
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("Controller.GetControlledObject", [](const TEArray<TScriptValue> &) -> TScriptValue {
    if (auto *ctrl = GameManager::Get().GetActiveController())
    {
        if (ctrl->GetControlledEntityID() != 0)
            return TScriptValue::Entity(ctrl->GetControlledEntityID());
    }
    return TScriptValue::Entity(GetControllerScriptState().ControlledEntityID);
});

TE_FUNCTION_LAMBDA("Controller.IsActionPressed", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    auto &state = GetControllerScriptState();
    if (!state.InputEnabled)
        return TScriptValue::Bool(false);
    TEString action = args[0].AsString();
    if (auto *ctrl = GameManager::Get().GetActiveController())
        return TScriptValue::Bool(ctrl->IsActionPressed(action));
    return TScriptValue::Bool(Abs(EvaluateContextAction(state.ActiveContext, action)) > 0.5f);
});

TE_FUNCTION_LAMBDA("Controller.GetActionValue", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Number(0.0);
    auto &state = GetControllerScriptState();
    if (!state.InputEnabled)
        return TScriptValue::Number(0.0);
    TEString action = args[0].AsString();
    if (auto *ctrl = GameManager::Get().GetActiveController())
        return TScriptValue::Number(ctrl->GetActionValue(action).GetAxis1D());
    return TScriptValue::Number(EvaluateContextAction(state.ActiveContext, action));
});

TE_FUNCTION_LAMBDA("Controller.GetAxis2D", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() < 2)
        return TScriptValue::Vec2(TEVector2(0.0f, 0.0f));
    auto &state = GetControllerScriptState();
    if (!state.InputEnabled)
        return TScriptValue::Vec2(TEVector2(0.0f, 0.0f));
    TEString xAct = args[0].AsString();
    TEString yAct = args[1].AsString();
    if (auto *ctrl = GameManager::Get().GetActiveController())
        return TScriptValue::Vec2(ctrl->GetAxis2D(xAct, yAct));
    return TScriptValue::Vec2(TEVector2(EvaluateContextAction(state.ActiveContext, xAct),
                                        EvaluateContextAction(state.ActiveContext, yAct)));
});

TE_FUNCTION_LAMBDA("Controller.SetMappingContext", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    auto imc = LoadOrGetMappingContext(args[0].AsString());
    if (!imc)
        return TScriptValue::Bool(false);
    GetControllerScriptState().ActiveContext = imc;
    if (auto *ctrl = GameManager::Get().GetActiveController())
        ctrl->SetMappingContext(imc);
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("Controller.AddMappingContext", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    auto imc = LoadOrGetMappingContext(args[0].AsString());
    if (!imc)
        return TScriptValue::Bool(false);
    int priority = args.size() >= 2 ? static_cast<int>(args[1].AsNumber()) : 0;
    InputSystem::Get().AddMappingContext(imc, priority);
    GetControllerScriptState().ActiveContext = imc;
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("Controller.RemoveMappingContext", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Nil();
    auto imc = LoadOrGetMappingContext(args[0].AsString());
    if (imc)
        InputSystem::Get().RemoveMappingContext(imc);
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("Controller.GetCursorWorldPos", [](const TEArray<TScriptValue> &) -> TScriptValue {
    return TScriptValue::Vec2(TEVector2(Input::GetMouseX(), Input::GetMouseY()));
});

TE_FUNCTION_LAMBDA("Controller.SetLookAtCursor", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    bool enabled = !args.empty() && args[0].AsBool();
    GetControllerScriptState().LookAtCursor = enabled;
    if (auto *ctrl = GameManager::Get().GetActiveController())
        ctrl->bEnableLookAtCursor = enabled;
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("Controller.SetInputEnabled", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    bool enabled = args.empty() || args[0].AsBool();
    GetControllerScriptState().InputEnabled = enabled;
    if (auto *ctrl = GameManager::Get().GetActiveController())
        ctrl->SetInputEnabled(enabled);
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("Controller.IsInputEnabled", [](const TEArray<TScriptValue> &) -> TScriptValue {
    if (auto *ctrl = GameManager::Get().GetActiveController())
        return TScriptValue::Bool(ctrl->IsInputEnabled());
    return TScriptValue::Bool(GetControllerScriptState().InputEnabled);
});

namespace
{
    struct GameManagerScriptState
    {
        bool MatchActive = false;
        bool Paused = false;
        float TimeScale = 1.0f;
        TEMap<int, uint64_t> PlayerEntities;
        TEMap<int, uint64_t> ControllerEntities;
        TEString PendingScenePath;
    };

    GameManagerScriptState &GetGameManagerScriptState()
    {
        static GameManagerScriptState s_State;
        return s_State;
    }
} // namespace

TE_FUNCTION_LAMBDA("GameManager.SpawnPlayer", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int playerIdx = args.empty() ? 0 : static_cast<int>(args[0].AsNumber());
    auto &gmState = GetGameManagerScriptState();
    auto it = gmState.PlayerEntities.find(playerIdx);
    uint64_t entityID = (it != gmState.PlayerEntities.end()) ? it->second : 0;
    return TScriptValue::Entity(entityID);
});

TE_FUNCTION_LAMBDA("GameManager.RespawnPlayer", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int playerIdx = args.empty() ? 0 : static_cast<int>(args[0].AsNumber());
    auto &gmState = GetGameManagerScriptState();
    auto it = gmState.PlayerEntities.find(playerIdx);
    uint64_t entityID = (it != gmState.PlayerEntities.end()) ? it->second : 0;
    return TScriptValue::Entity(entityID);
});

TE_FUNCTION_LAMBDA("GameManager.GetPlayer", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int playerIdx = args.empty() ? 0 : static_cast<int>(args[0].AsNumber());
    auto &gmState = GetGameManagerScriptState();
    auto it = gmState.PlayerEntities.find(playerIdx);
    return TScriptValue::Entity(it != gmState.PlayerEntities.end() ? it->second : 0);
});

TE_FUNCTION_LAMBDA("GameManager.GetController", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int playerIdx = args.empty() ? 0 : static_cast<int>(args[0].AsNumber());
    auto &gmState = GetGameManagerScriptState();
    auto it = gmState.ControllerEntities.find(playerIdx);
    return TScriptValue::Entity(it != gmState.ControllerEntities.end() ? it->second : 0);
});

TE_FUNCTION_LAMBDA("GameManager.StartMatch", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto &gmState = GetGameManagerScriptState();
    gmState.MatchActive = true;
    gmState.Paused = false;
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("GameManager.EndMatch", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    bool victory = !args.empty() && args[0].AsBool();
    auto &gmState = GetGameManagerScriptState();
    gmState.MatchActive = false;
    TE_CORE_INFO("[GameManager] Match ended (victory={0})", victory ? "true" : "false");
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("GameManager.PauseGame", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    bool paused = args.empty() || args[0].AsBool();
    GetGameManagerScriptState().Paused = paused;
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("GameManager.IsPaused", [](const TEArray<TScriptValue> &) -> TScriptValue {
    return TScriptValue::Bool(GetGameManagerScriptState().Paused);
});

TE_FUNCTION_LAMBDA("GameManager.LoadScene", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.empty())
        return TScriptValue::Bool(false);
    GetGameManagerScriptState().PendingScenePath = args[0].AsString();
    return TScriptValue::Bool(!GetGameManagerScriptState().PendingScenePath.IsEmpty());
});

TE_FUNCTION_LAMBDA("GameManager.SetTimeScale", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    float scale = args.empty() ? 1.0f : static_cast<float>(args[0].AsNumber());
    GetGameManagerScriptState().TimeScale = Max(0.0f, scale);
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("GameManager.GetTimeScale", [](const TEArray<TScriptValue> &) -> TScriptValue {
    return TScriptValue::Number(GetGameManagerScriptState().TimeScale);
});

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

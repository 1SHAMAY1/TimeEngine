#pragma once
#include "InputComponent.hpp"
#include "InputMappingContext.hpp"
#include "InputRemapper.hpp"

class EntityManager;

class TE_API InputSystem
{
public:
    static InputSystem &Get();

    void AddMappingContext(TERef<InputMappingContext> context, int priority = 0);
    void RemoveMappingContext(TERef<InputMappingContext> context);

    void Update(float deltaTime, EntityManager *entityManager = nullptr);

    static float EvaluateMapping(const ActionKeyMapping &mapping, float extraDeadzone = 0.0f);

    void SetRemapper(TERef<InputRemapper> remapper) { m_Remapper = remapper; }

private:
    InputSystem() = default;

    struct ContextPriority
    {
        TERef<InputMappingContext> Context;
        int Priority;
    };

    TEArray<ContextPriority> m_Contexts;
    TERef<InputRemapper> m_Remapper;
};

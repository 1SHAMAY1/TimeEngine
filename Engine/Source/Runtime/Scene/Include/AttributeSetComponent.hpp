#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

class TE_API AttributeSetComponent : public TComponent
{
public:
    GENERATED_BODY(AttributeSetComponent)

    T_PROPERTY(float, MaxHealth, "Max Health", 100.0f)
    T_PROPERTY(float, Health, "Health", 100.0f)
    T_PROPERTY(float, MaxMana, "Max Mana", 50.0f)
    T_PROPERTY(float, Mana, "Mana", 50.0f)
    T_PROPERTY(float, Attack, "Attack", 10.0f)
    T_PROPERTY(float, Defense, "Defense", 2.0f)
    T_PROPERTY(int, Level, "Level", 1)

    AttributeSetComponent() = default;
    virtual ~AttributeSetComponent() override = default;

    float ApplyDamage(float rawDamage)
    {
        float effective = Max(0.0f, rawDamage - Defense);
        Health = Clamp(Health - effective, 0.0f, MaxHealth);
        return effective;
    }

    void Heal(float amount)
    {
        if (amount > 0.0f)
            Health = Clamp(Health + amount, 0.0f, MaxHealth);
    }

    bool SpendMana(float cost)
    {
        if (cost < 0.0f || Mana < cost)
            return false;
        Mana -= cost;
        return true;
    }

    bool IsAlive() const { return Health > 0.0f; }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(AttributeSetComponent, "Attribute Set Component")
T_REGISTER_PROPERTY(AttributeSetComponent, float, MaxHealth, "Max Health")
T_REGISTER_PROPERTY(AttributeSetComponent, float, Health, "Health")
T_REGISTER_PROPERTY(AttributeSetComponent, float, MaxMana, "Max Mana")
T_REGISTER_PROPERTY(AttributeSetComponent, float, Mana, "Mana")
T_REGISTER_PROPERTY(AttributeSetComponent, float, Attack, "Attack")
T_REGISTER_PROPERTY(AttributeSetComponent, float, Defense, "Defense")
T_REGISTER_PROPERTY(AttributeSetComponent, int, Level, "Level")
T_REGISTER_PRESET(AttributeSetComponent, "Attribute Set", "RPG",
                  [](EntityID id, EntityManager *em) { em->AddComponent<AttributeSetComponent>(id); })
#endif

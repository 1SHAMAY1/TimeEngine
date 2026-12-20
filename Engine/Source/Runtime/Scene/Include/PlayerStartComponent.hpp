#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

TE_CLASS()
class TE_API PlayerStartComponent : public TComponent
{
public:
    GENERATED_BODY(PlayerStartComponent)

    TE_PROPERTY(int, PlayerIndex, "Player Index", 0)
    TE_PROPERTY(bool, bIsEnabled, "Enabled", true)

    PlayerStartComponent() = default;
    virtual ~PlayerStartComponent() override = default;

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override
    {
        if (!renderer)
            return;

        // Render editor spawn point indicator circle and arrow
        TEVector2 worldPos = {worldModel.m[3][0], worldModel.m[3][1]};
        renderer->DrawCircle(worldPos, 0.4f, TEColor(0.2f, 0.8f, 1.0f, 0.8f));
        renderer->DrawQuad(TEMatrix4::Scale(worldModel, TEVector(0.5f, 0.5f, 1.0f)), TEColor(0.2f, 0.8f, 1.0f, 0.5f));
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PlayerStartComponent, "Player Start Component")
TE_REGISTER_PROPERTY(PlayerStartComponent, int, PlayerIndex, "Player Index")
TE_REGISTER_PROPERTY(PlayerStartComponent, bool, bIsEnabled, "Enabled")
TE_REGISTER_PRESET(PlayerStart, "Player Start", "Gameplay",
                  [](EntityID id, EntityManager *em) { em->AddComponent<PlayerStartComponent>(id); })
#endif

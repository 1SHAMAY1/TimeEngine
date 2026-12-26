#pragma once
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Player Start Component", Category = "Gameplay")
class TE_API PlayerStartComponent
{
public:
    GENERATED_BODY(PlayerStartComponent)

    TE_PROPERTY(DisplayName = "Player Index")
    int PlayerIndex = 0;
    TE_PROPERTY(DisplayName = "Enabled")
    bool bIsEnabled = true;

    PlayerStartComponent() = default;
    ~PlayerStartComponent() = default;

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer)
            return;

        // Render editor spawn point indicator circle and arrow
        TEVector2 worldPos = {worldModel.m[3][0], worldModel.m[3][1]};
        renderer->DrawCircle(worldPos, 0.4f, TEColor(0.2f, 0.8f, 1.0f, 0.8f));
        renderer->DrawQuad(TEMatrix4::Scale(worldModel, TEVector(0.5f, 0.5f, 1.0f)), TEColor(0.2f, 0.8f, 1.0f, 0.5f));
    }
};


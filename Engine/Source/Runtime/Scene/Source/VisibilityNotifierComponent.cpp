#include "PreRequisites.h"
#include "VisibilityNotifierComponent.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "PlayerCameraComponent.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Scene.hpp"

void VisibilityNotifierComponent::Tick(float deltaTime, EntityManager *em, EntityID ownerID)
{
    (void)deltaTime;
    if (!em || !em->IsValid(ownerID))
        return;

    auto *ownerTC = em->GetComponent<TransformComponent>(ownerID);
    if (!ownerTC)
        return;

    TEVector2 currentPos = {ownerTC->Transform.Position.x, ownerTC->Transform.Position.y};

    // Check against active camera if present
    bool onScreen = true; // default on screen if no camera bounds restrict
    bool foundCamera = false;
    ComponentQuery<TransformComponent, PlayerCameraComponent> camQuery(*em);
    camQuery.ForEach(
        [&](EntityID, TransformComponent &camTC, PlayerCameraComponent &cam)
        {
            if (foundCamera)
                return;
            foundCamera = true;
            float halfW = 640.0f;
            float halfH = 360.0f;
            if (cam.OrthographicSize > 0.001f)
            {
                halfW = cam.OrthographicSize * 100.0f;
                halfH = cam.OrthographicSize * 56.25f;
            }

            float minX = camTC.Transform.Position.x - halfW - BoundsSize.x * 0.5f;
            float maxX = camTC.Transform.Position.x + halfW + BoundsSize.x * 0.5f;
            float minY = camTC.Transform.Position.y - halfH - BoundsSize.y * 0.5f;
            float maxY = camTC.Transform.Position.y + halfH + BoundsSize.y * 0.5f;

            onScreen = (currentPos.x >= minX && currentPos.x <= maxX && currentPos.y >= minY && currentPos.y <= maxY);
        });

    if (onScreen != m_bIsOnScreen)
    {
        m_bIsOnScreen = onScreen;
        if (auto *sc = em->GetComponent<ScriptComponent>(ownerID))
        {
            const TEString evt = m_bIsOnScreen ? "on_screen_entered" : "on_screen_exited";
            for (auto &script : sc->Scripts)
                script.DispatchTimer(evt);
        }
    }
}

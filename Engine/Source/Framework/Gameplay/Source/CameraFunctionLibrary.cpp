#include "PreRequisites.h"
#include "CameraFunctionLibrary.hpp"
#include "PlayerCameraComponent.hpp"
#include "ParallaxComponent.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("Camera2D.AddTrauma", &CameraFunctionLibrary::AddTrauma)
TE_FUNCTION("Camera2D.GetTrauma", &CameraFunctionLibrary::GetTrauma)
TE_FUNCTION("Camera2D.TriggerShake", &CameraFunctionLibrary::TriggerShake)
TE_FUNCTION("Camera2D.Deflect", &CameraFunctionLibrary::Deflect)
TE_FUNCTION("Camera2D.SetPixelPerfect", &CameraFunctionLibrary::SetPixelPerfect)
TE_FUNCTION("Camera2D.SetDeadzone", &CameraFunctionLibrary::SetDeadzone)
TE_FUNCTION("Camera2D.SetBounds", &CameraFunctionLibrary::SetBounds)
TE_FUNCTION("Camera2D.SetParallaxScroll", &CameraFunctionLibrary::SetParallaxScroll)

static PlayerCameraComponent *GetCameraComp(uint32_t entityID)
{
    auto scene = SceneManager::Get().GetActiveScene();
    if (!scene)
        return nullptr;

    EntityManager &em = scene->GetEntityManager();
    Entity e(static_cast<EntityID>(entityID), &em);
    if (!e.IsValid())
        return nullptr;

    return e.GetComponent<PlayerCameraComponent>();
}

static ParallaxComponent *GetParallaxComp(uint32_t entityID)
{
    auto scene = SceneManager::Get().GetActiveScene();
    if (!scene)
        return nullptr;

    EntityManager &em = scene->GetEntityManager();
    Entity e(static_cast<EntityID>(entityID), &em);
    if (!e.IsValid())
        return nullptr;

    return e.GetComponent<ParallaxComponent>();
}

void CameraFunctionLibrary::AddTrauma(uint32_t entityID, float amount)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
        cam->AddTrauma(amount);
}

float CameraFunctionLibrary::GetTrauma(uint32_t entityID)
{
    auto *cam = GetCameraComp(entityID);
    return cam ? cam->GetTrauma() : 0.0f;
}

void CameraFunctionLibrary::TriggerShake(uint32_t entityID, float intensity, float duration, float frequency)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
        cam->TriggerShake(intensity, duration, frequency);
}

void CameraFunctionLibrary::Deflect(uint32_t entityID, float deflectX, float deflectY, float recoverySpeed)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
        cam->Deflect(TEVector2(deflectX, deflectY), recoverySpeed);
}

void CameraFunctionLibrary::SetPixelPerfect(uint32_t entityID, bool enabled, float ppu)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
    {
        cam->bPixelPerfect = enabled;
        cam->PixelsPerUnit = ppu > 0.0f ? ppu : 16.0f;
    }
}

void CameraFunctionLibrary::SetDeadzone(uint32_t entityID, bool enabled, float width, float height)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
    {
        cam->bUseDeadzone = enabled;
        cam->DeadzoneSize = TEVector2(width, height);
    }
}

void CameraFunctionLibrary::SetBounds(uint32_t entityID, bool enabled, float minX, float minY, float maxX, float maxY)
{
    auto *cam = GetCameraComp(entityID);
    if (cam)
    {
        cam->bClampToBounds = enabled;
        cam->MinBounds = TEVector2(minX, minY);
        cam->MaxBounds = TEVector2(maxX, maxY);
    }
}

void CameraFunctionLibrary::SetParallaxScroll(uint32_t entityID, float factorX, float factorY, float autoX, float autoY)
{
    auto *parallax = GetParallaxComp(entityID);
    if (parallax)
    {
        parallax->ScrollFactor = TEVector2(factorX, factorY);
        parallax->AutoScrollSpeed = TEVector2(autoX, autoY);
    }
}

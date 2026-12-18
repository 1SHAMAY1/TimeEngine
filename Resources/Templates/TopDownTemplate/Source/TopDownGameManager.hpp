#pragma once

#include "PreRequisites.h"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "SpriteComponent.hpp"
#include "RigidBody2DComponent.hpp"
#include "BoxColliderComponent.hpp"
#include "AudioListenerComponent.hpp"
#include "AudioSource2DComponent.hpp"
#include "PlayerCameraComponent.hpp"
#include "TopDownGameManagerAsset.hpp"
#include "TopDownPlayerAsset.hpp"
#include "TopDownPlayerControllerAsset.hpp"
#include "TopDownUIAsset.hpp"
#include "TopDownCollectibleAsset.hpp"
#include "TopDownHazardAsset.hpp"
#include "TopDownPlayer.hpp"
#include "TopDownPlayerController.hpp"

class TopDownGameManager
{
public:
    TopDownGameManager() = default;
    ~TopDownGameManager() = default;

    void Initialize(TERef<Scene> scene = nullptr);
    void Update(float dt);

    TERef<Scene> GetScene() const { return m_Scene; }
    Entity GetPlayerEntity() const { return m_PlayerEntity; }
    const TopDownPlayer &GetPlayer() const { return m_Player; }

    TERef<TopDownGameManagerAsset> GetAsset() const { return m_Asset; }
    int32_t GetScore() const { return m_Score; }

private:
    void BuildArena();
    void SpawnPlayer();
    void SpawnCollectibles();
    void SpawnHazards();
    Entity CreateObstacle(const TEString &name, const TEVector2 &position, const TEVector2 &size, const TEColor &color);

    TERef<TopDownGameManagerAsset> m_Asset;
    TERef<TopDownPlayerAsset> m_PlayerAsset;
    TERef<TopDownPlayerControllerAsset> m_ControllerAsset;
    TERef<TopDownUIAsset> m_UIAsset;
    TERef<TopDownCollectibleAsset> m_CollectibleAsset;
    TERef<TopDownHazardAsset> m_HazardAsset;

    TERef<Scene> m_Scene;
    Entity m_PlayerEntity;
    TEArray<Entity> m_CollectibleEntities;
    TEArray<Entity> m_HazardEntities;

    TopDownPlayer m_Player;

    int32_t m_Score = 0;
    float m_SurvivalTime = 0.0f;
    float m_ImpactDebounceTimer = 0.0f;
    float m_TotalAnimTime = 0.0f;

    TopDownPlayerController *GetController() const
    {
        return m_PlayerEntity.IsValid() ? m_PlayerEntity.GetComponent<TopDownPlayerController>() : nullptr;
    }
};

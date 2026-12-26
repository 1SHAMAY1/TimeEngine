#pragma once
#include "GameManagerAsset.hpp"
#include "2DPlayer.hpp"
#include "2DPlayerController.hpp"
#include "PlayerStartComponent.hpp"
#include "ComponentRegistry.hpp"

class TE_API GameManager
{
public:
    static GameManager &Get();
    void RegisterGameplayComponents();
    void Init();
    void Update(float dt);

    void SetActiveControllerEntity(EntityID controllerEntity) { m_ActiveControllerEntity = controllerEntity; }
    EntityID GetActiveControllerEntity() const { return m_ActiveControllerEntity; }

private:
    EntityID m_ActiveControllerEntity = NullEntity;
};

TE_CLASS(Component, DisplayName = "Game Manager", Category = "Gameplay & Managers")
class TE_API GameManagerComponent
{
public:
    GENERATED_BODY(GameManagerComponent)

    TE_PROPERTY(DisplayName = "Game Manager Class")
    TEClassPtr<GameManagerAsset> GameManagerClass = {};

    GameManagerComponent() = default;
    ~GameManagerComponent() = default;
};


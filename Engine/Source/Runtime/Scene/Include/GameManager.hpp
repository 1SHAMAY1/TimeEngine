#pragma once
#include "GameManagerAsset.hpp"
#include "2DPlayerController.hpp"
#include "PlayerBase.hpp"
#include "PlayerControllerBase.hpp"
#include "PlayerStartComponent.hpp"
#include "TComponent.hpp"
#include "ComponentRegistry.hpp"

class TE_API GameManager
{
public:
    static GameManager &Get();
    void RegisterGameplayComponents();
    void Init();
    void Update(float dt);

    void SetActiveController(PlayerControllerBase *controller) { m_ActiveController = controller; }
    PlayerControllerBase *GetActiveController() const { return m_ActiveController; }

private:
    PlayerControllerBase *m_ActiveController = nullptr;
};

TE_CLASS()
class TE_API GameManagerComponent : public TComponent
{
public:
    GENERATED_BODY(GameManagerComponent)

    TE_PROPERTY(TEClassPtr<GameManagerAsset>, GameManagerClass, "Game Manager Class", {})

    GameManagerComponent() = default;
    virtual ~GameManagerComponent() override = default;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(GameManagerComponent, "Game Manager")
TE_REGISTER_PROPERTY(GameManagerComponent, TEClassPtr<GameManagerAsset>, GameManagerClass, "Game Manager Class")
TE_REGISTER_PRESET(GameManagerComponent, "Game Manager", "Gameplay & Managers",
                  [](EntityID id, EntityManager *em) { em->AddComponent<GameManagerComponent>(id); })
#endif

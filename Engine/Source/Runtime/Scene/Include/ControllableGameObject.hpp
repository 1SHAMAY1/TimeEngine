#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

class PlayerControllerBase;

TE_CLASS()
class TE_API ControllableGameObject : public TComponent
{
public:
    GENERATED_BODY(ControllableGameObject)

    TE_PROPERTY()
    bool bInputEnabled = true;

    virtual void EnableInput() { bInputEnabled = true; }
    virtual void DisableInput() { bInputEnabled = false; }
    bool IsInputEnabled() const { return bInputEnabled; }

    PlayerControllerBase *GetController() const { return m_PossessingController; }
    virtual void OnPossessedBy(PlayerControllerBase *controller) { m_PossessingController = controller; }
    virtual void OnUnpossessed() { m_PossessingController = nullptr; }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    PlayerControllerBase *m_PossessingController = nullptr;
};

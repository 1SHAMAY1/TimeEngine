#pragma once
#include "ComponentRegistry.hpp"

enum class ECameraSelectionMode
{
    DedicatedPlayerCamera = 0, // Smooth Follow & Shake & Deflect
    SceneOrthographicCamera = 1,
    PerspectiveCamera = 2,
    None = 3
};

TE_CLASS(Component, DisplayName = "Player 2D", Category = "Gameplay", IconKey = "Assets/Gameplay/PlayerIcon")
class TE_API Player2D
{
public:
    GENERATED_BODY(Player2D)

    TE_PROPERTY()
    bool bInputEnabled = true;

    TE_PROPERTY(DisplayName = "Camera Selection Mode")
    ECameraSelectionMode SelectedCameraMode = ECameraSelectionMode::DedicatedPlayerCamera;

    EntityID PossessingControllerEntity = NullEntity;

    void EnableInput() { bInputEnabled = true; }
    void DisableInput() { bInputEnabled = false; }
    bool IsInputEnabled() const { return bInputEnabled; }

    void Update(float dt) { (void)dt; }
};


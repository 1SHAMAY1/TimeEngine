#pragma once
#include "PreRequisites.h"
#include "AssetComponentContainer.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS()
class TE_API PlayerAsset
{
public:
    GENERATED_BODY(PlayerAsset)

    PlayerAsset();
    virtual ~PlayerAsset() = default;
    void EnsureDefaultComponents();

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

    const TEString &GetSpritePath() const { return m_SpritePath; }
    void SetSpritePath(const TEString &path) { m_SpritePath = path; }

    const TEString &GetDefaultMovementMode() const { return m_DefaultMovementMode; }
    void SetDefaultMovementMode(const TEString &mode) { m_DefaultMovementMode = mode; }

    float GetMaxSpeed() const { return m_MaxSpeed; }
    void SetMaxSpeed(float speed) { m_MaxSpeed = speed; }

    float GetAcceleration() const { return m_Acceleration; }
    void SetAcceleration(float acc) { m_Acceleration = acc; }

    float GetFriction() const { return m_Friction; }
    void SetFriction(float friction) { m_Friction = friction; }

    float GetJumpForce() const { return m_JumpForce; }
    void SetJumpForce(float force) { m_JumpForce = force; }

    const TEVector2 &GetColliderSize() const { return m_ColliderSize; }
    void SetColliderSize(const TEVector2 &size) { m_ColliderSize = size; }

    const TEString &GetSourceText() const { return m_SourceText; }
    void SetSourceText(const TEString &text) { m_SourceText = text; }

    AssetComponentContainer &GetComponents() { return m_Components; }
    const AssetComponentContainer &GetComponents() const { return m_Components; }

    TE_PROPERTY(DisplayName = "Anim State Machine", Category = "Asset:AnimStateMachine")
    TEString m_AnimStateMachinePath = "";

    TE_PROPERTY(DisplayName = "Default Controller", Category = "Asset:PlayerController")
    TEString m_DefaultControllerPath = "";

    TE_PROPERTY(DisplayName = "Player Tag", Category = "Player")
    TEString m_PlayerTag = "Player";

private:
    AssetComponentContainer m_Components;
    TEString m_Name = "NewPlayer";
    TEString m_SpritePath = "";
    TEString m_DefaultMovementMode = "Walk";
    float m_MaxSpeed = 8.0f;
    float m_Acceleration = 30.0f;
    float m_Friction = 12.0f;
    float m_JumpForce = 10.0f;
    TEVector2 m_ColliderSize = {1.0f, 1.0f};
    TEString m_SourceText = "// Player - TScript\n"
                            "// Variables are declared in the Variables panel (Bottom-Left).\n"
                            "// ECS components (PlayerMovementComponent2D, CapsuleColliderComponent, etc.) are managed "
                            "in the ECS Hierarchy (Top-Left).\n\n"
                            "on_ready() {\n"
                            "    Health = MaxHealth;\n"
                            "}\n\n"
                            "on_update(float dt) {\n"
                            "    // Deterministic per-tick gameplay logic\n"
                            "}\n\n"
                            "on_collision(other) {\n"
                            "    // Handle ground contact, pickups, or damage\n"
                            "}\n";
};

#pragma once
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"
#include "MovementMode.hpp"

TE_CLASS()
class TE_API PlayerMovementComponent2D : public MovementComponentBase
{
public:
    TEPROPERTY()
    TEString DefaultMovementMode = "Walk";

    TEPROPERTY()
    TEString ActiveMovementMode = "Walk";

    TEPROPERTY()
    float Acceleration = 30.0f;

    TEPROPERTY()
    float Friction = 12.0f;

    TEPROPERTY()
    float JumpForce = 10.0f;

    TEPROPERTY()
    bool bIsGrounded = false;

    PlayerMovementComponent2D();
    virtual ~PlayerMovementComponent2D() = default;

    void RegisterMovementMode(const TEString &name, const TERef<MovementMode> &mode);
    void SetMovementMode(const TEString &name);
    TERef<MovementMode> GetActiveMovementMode() const;
    const TEString &GetActiveMovementModeName() const { return ActiveMovementMode; }

    TERef<MovementMode> GetDefaultMovementMode() const;
    const TEString &GetDefaultMovementModeName() const { return DefaultMovementMode; }
    void SetDefaultMovementMode(const TEString &name);
    void ResetToDefaultMovementMode();

    const TEMap<TEString, TERef<MovementMode>> &GetMovementModes() const { return m_MovementModes; }

    void AddInputVector(const TEVector2 &input);
    const TEVector2 &GetInputVector() const { return m_InputVector; }
    void ClearInputVector() { m_InputVector = {0.0f, 0.0f}; }

    void Jump();

    virtual void UpdateMovement(float dt) override;

    inline static const TEString StaticClassName = "PlayerMovementComponent2D";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    void EnsureDefaultModesRegistered();

    TEMap<TEString, TERef<MovementMode>> m_MovementModes;
    TEVector2 m_InputVector = {0.0f, 0.0f};
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(PlayerMovementComponent2D, "Player Movement 2D Component")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, TEString, DefaultMovementMode, "Default Movement Mode")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, TEString, ActiveMovementMode, "Active Movement Mode")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, float, MaxSpeed, "Max Speed")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, float, Acceleration, "Acceleration")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, float, Friction, "Friction")
T_REGISTER_PROPERTY(PlayerMovementComponent2D, float, JumpForce, "Jump Force")
T_REGISTER_PRESET(PlayerMovement2D, "Player Movement 2D", "Gameplay",
                  [](EntityID id, EntityManager *em) { em->AddComponent<PlayerMovementComponent2D>(id); })
#endif

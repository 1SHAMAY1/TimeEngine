#pragma once
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"
#include "MovementMode.hpp"

TE_CLASS()
class TE_API PlayerMovementComponent2D : public MovementComponentBase
{
public:
    GENERATED_BODY(PlayerMovementComponent2D)

    TE_PROPERTY(DisplayName = "Default Movement Mode", Category = "Movement")
    TEString DefaultMovementMode = "Walk";

    TE_PROPERTY(DisplayName = "Active Movement Mode", Category = "Movement")
    TEString ActiveMovementMode = "Walk";

    TE_PROPERTY(DisplayName = "Acceleration", Category = "Movement")
    float Acceleration = 30.0f;

    TE_PROPERTY(DisplayName = "Friction", Category = "Movement")
    float Friction = 12.0f;

    TE_PROPERTY(DisplayName = "Jump Force", Category = "Movement")
    float JumpForce = 10.0f;

    TE_PROPERTY(DisplayName = "Is Grounded", Category = "Movement")
    bool bIsGrounded = false;

    PlayerMovementComponent2D();
    virtual ~PlayerMovementComponent2D() = default;

    void RegisterMovementMode(const TEString &name, const TERef<MovementMode> &mode);

    TE_FUNCTION()
    void SetMovementMode(const TEString &name);

    TERef<MovementMode> GetActiveMovementMode() const;

    TE_FUNCTION()
    const TEString &GetActiveMovementModeName() const { return ActiveMovementMode; }

    TERef<MovementMode> GetDefaultMovementMode() const;

    TE_FUNCTION()
    const TEString &GetDefaultMovementModeName() const { return DefaultMovementMode; }

    TE_FUNCTION()
    void SetDefaultMovementMode(const TEString &name);

    TE_FUNCTION()
    void ResetToDefaultMovementMode();

    const TEMap<TEString, TERef<MovementMode>> &GetMovementModes() const { return m_MovementModes; }

    TE_FUNCTION()
    void AddInputVector(const TEVector2 &input);

    TE_FUNCTION()
    const TEVector2 &GetInputVector() const { return m_InputVector; }

    TE_FUNCTION()
    void ClearInputVector() { m_InputVector = {0.0f, 0.0f}; }

    TE_FUNCTION()
    void Jump();

    virtual void UpdateMovement(float dt) override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    void EnsureDefaultModesRegistered();

    TEMap<TEString, TERef<MovementMode>> m_MovementModes;
    TEVector2 m_InputVector = {0.0f, 0.0f};
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PlayerMovementComponent2D, "Player Movement 2D Component")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, TEString, DefaultMovementMode, "Default Movement Mode")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, TEString, ActiveMovementMode, "Active Movement Mode")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, float, MaxSpeed, "Max Speed")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, float, Acceleration, "Acceleration")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, float, Friction, "Friction")
TE_REGISTER_PROPERTY(PlayerMovementComponent2D, float, JumpForce, "Jump Force")
TE_REGISTER_PRESET(PlayerMovement2D, "Player Movement 2D", "Gameplay",
                  [](EntityID id, EntityManager *em) { em->AddComponent<PlayerMovementComponent2D>(id); })
#endif

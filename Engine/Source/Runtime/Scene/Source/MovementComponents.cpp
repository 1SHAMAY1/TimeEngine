#include "PreRequisites.h"
#include "RigidBody2DComponent.hpp"
#include "EntityManager.hpp"
#include "PlayerMovementComponent2D.hpp"
#include "ProjectileMovementComponent.hpp"
#include "RotationComponent.hpp"

// Helper to ensure an entity has a RigidBody2DComponent
static RigidBody2DComponent *EnsureRigidBody2D(Entity entity)
{
    if (!entity.IsValid())
        return nullptr;

    if (!entity.HasComponent<RigidBody2DComponent>())
    {
        return entity.AddComponent<RigidBody2DComponent>();
    }
    return entity.GetComponent<RigidBody2DComponent>();
}

// ==========================================
// Built-in 2D Movement Modes (Walk, Run, Fall, Fly)
// ==========================================
namespace
{
class WalkMovementMode : public MovementMode
{
public:
    WalkMovementMode() : MovementMode("Walk") {}

    virtual bool CanTransitionTo(const TEString &targetMode, const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (targetMode == "Fall")
            return !pmc->bIsGrounded;
        return true;
    }

    virtual TEString EvaluateTransitions(const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (!pmc->bIsGrounded)
            return "Fall";
        return "";
    }

    virtual void SimulationTick(float dt, MovementComponentBase &base) override
    {
        auto *pmc = static_cast<PlayerMovementComponent2D *>(&base);
        TEVector2 input = pmc->GetInputVector();
        float targetVelX = input.x * pmc->MaxSpeed;
        pmc->Velocity.x += (targetVelX - pmc->Velocity.x) * Min(1.0f, pmc->Acceleration * dt);

        if (input.x == 0.0f)
            pmc->Velocity.x -= pmc->Velocity.x * Min(1.0f, pmc->Friction * dt);
    }
};

class RunMovementMode : public MovementMode
{
public:
    RunMovementMode() : MovementMode("Run") { SetFloat("SprintMultiplier", 1.5f); }

    virtual bool CanTransitionTo(const TEString &targetMode, const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (targetMode == "Fall")
            return !pmc->bIsGrounded;
        return true;
    }

    virtual TEString EvaluateTransitions(const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (!pmc->bIsGrounded)
            return "Fall";
        return "";
    }

    virtual void SimulationTick(float dt, MovementComponentBase &base) override
    {
        auto *pmc = static_cast<PlayerMovementComponent2D *>(&base);
        TEVector2 input = pmc->GetInputVector();
        float mult = GetFloat("SprintMultiplier", 1.5f);
        float targetVelX = input.x * pmc->MaxSpeed * mult;
        pmc->Velocity.x += (targetVelX - pmc->Velocity.x) * Min(1.0f, pmc->Acceleration * dt);

        if (input.x == 0.0f)
            pmc->Velocity.x -= pmc->Velocity.x * Min(1.0f, pmc->Friction * dt);
    }
};

class FallMovementMode : public MovementMode
{
public:
    FallMovementMode() : MovementMode("Fall") {}

    virtual bool CanTransitionTo(const TEString &targetMode, const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (targetMode == "Walk" || targetMode == "Run")
            return pmc->bIsGrounded;
        return true;
    }

    virtual TEString EvaluateTransitions(const MovementComponentBase &base) const override
    {
        const auto *pmc = static_cast<const PlayerMovementComponent2D *>(&base);
        if (pmc->bIsGrounded)
            return "Walk";
        return "";
    }

    virtual void SimulationTick(float dt, MovementComponentBase &base) override
    {
        auto *pmc = static_cast<PlayerMovementComponent2D *>(&base);
        TEVector2 input = pmc->GetInputVector();
        float targetVelX = input.x * pmc->MaxSpeed;
        pmc->Velocity.x += (targetVelX - pmc->Velocity.x) * Min(1.0f, pmc->Acceleration * 0.5f * dt);
    }
};

class FlyMovementMode : public MovementMode
{
public:
    FlyMovementMode() : MovementMode("Fly") {}

    virtual void SimulationTick(float dt, MovementComponentBase &base) override
    {
        auto *pmc = static_cast<PlayerMovementComponent2D *>(&base);
        TEVector2 input = pmc->GetInputVector();
        TEVector2 targetVel = {0.0f, 0.0f};
        if (input.LengthSquared() > 0.001f)
        {
            input = input.Normalized();
            targetVel = input * pmc->MaxSpeed;
        }

        pmc->Velocity.x += (targetVel.x - pmc->Velocity.x) * Min(1.0f, pmc->Acceleration * dt);
        pmc->Velocity.y += (targetVel.y - pmc->Velocity.y) * Min(1.0f, pmc->Acceleration * dt);

        if (input.LengthSquared() <= 0.001f)
        {
            pmc->Velocity.x -= pmc->Velocity.x * Min(1.0f, pmc->Friction * dt);
            pmc->Velocity.y -= pmc->Velocity.y * Min(1.0f, pmc->Friction * dt);
        }
    }
};
} // namespace

// ==========================================
// PlayerMovementComponent2D Implementation
// ==========================================

PlayerMovementComponent2D::PlayerMovementComponent2D()
{
    EnsureDefaultModesRegistered();
}

void PlayerMovementComponent2D::EnsureDefaultModesRegistered()
{
    if (!m_MovementModes.Find("Walk"))
        m_MovementModes["Walk"] = CreateRef<WalkMovementMode>();
    if (!m_MovementModes.Find("Run"))
        m_MovementModes["Run"] = CreateRef<RunMovementMode>();
    if (!m_MovementModes.Find("Fall"))
        m_MovementModes["Fall"] = CreateRef<FallMovementMode>();
    if (!m_MovementModes.Find("Fly"))
        m_MovementModes["Fly"] = CreateRef<FlyMovementMode>();
}

void PlayerMovementComponent2D::RegisterMovementMode(const TEString &name, const TERef<MovementMode> &mode)
{
    if (!name.IsEmpty() && mode)
        m_MovementModes[name] = mode;
}

void PlayerMovementComponent2D::SetMovementMode(const TEString &name)
{
    EnsureDefaultModesRegistered();
    if (name == ActiveMovementMode || !m_MovementModes.Find(name))
        return;

    if (auto cur = GetActiveMovementMode())
    {
        if (!cur->CanTransitionTo(name, *this))
            return;
        cur->OnExitMode(*this);
    }

    ActiveMovementMode = name;

    if (auto next = GetActiveMovementMode())
        next->OnEnterMode(*this);
}

TERef<MovementMode> PlayerMovementComponent2D::GetActiveMovementMode() const
{
    auto *found = m_MovementModes.Find(ActiveMovementMode);
    return found ? *found : nullptr;
}

TERef<MovementMode> PlayerMovementComponent2D::GetDefaultMovementMode() const
{
    auto *found = m_MovementModes.Find(DefaultMovementMode);
    return found ? *found : nullptr;
}

void PlayerMovementComponent2D::SetDefaultMovementMode(const TEString &name)
{
    EnsureDefaultModesRegistered();
    if (m_MovementModes.Find(name))
        DefaultMovementMode = name;
}

void PlayerMovementComponent2D::ResetToDefaultMovementMode()
{
    SetMovementMode(DefaultMovementMode);
}

void PlayerMovementComponent2D::AddInputVector(const TEVector2 &input)
{
    m_InputVector.x += input.x;
    m_InputVector.y += input.y;
}

void PlayerMovementComponent2D::Jump()
{
    Entity ownerEntity = GetOwnerEntity();
    RigidBody2DComponent *rb = EnsureRigidBody2D(ownerEntity);

    if (ActiveMovementMode != "Fly" && rb)
    {
        Velocity.y = JumpForce;
        TEVector2 vel = rb->GetLinearVelocity();
        vel.y = JumpForce;
        rb->SetLinearVelocity(vel);
        bIsGrounded = false;
        SetMovementMode("Fall");
    }
}

void PlayerMovementComponent2D::UpdateMovement(float dt)
{
    if (!bMovementEnabled || dt <= 0.0f)
        return;

    EnsureDefaultModesRegistered();

    Entity ownerEntity = GetOwnerEntity();
    RigidBody2DComponent *rb = EnsureRigidBody2D(ownerEntity);
    if (!rb)
        return;

    // 1. Evaluate auto-transitions on active mode
    if (auto activeMode = GetActiveMovementMode())
    {
        TEString nextMode = activeMode->EvaluateTransitions(*this);
        if (!nextMode.IsEmpty() && nextMode != ActiveMovementMode)
        {
            SetMovementMode(nextMode);
            activeMode = GetActiveMovementMode();
        }

        // Preserve physics gravity Y when not in Fly mode
        if (ActiveMovementMode != "Fly")
            Velocity.y = rb->GetLinearVelocity().y;

        if (activeMode)
            activeMode->SimulationTick(dt, *this);
    }

    // 2. Apply velocity directly to RigidBody2D
    rb->SetLinearVelocity(Velocity);

    // 3. Reset input vector for next tick
    ClearInputVector();
}

// ==========================================
// ProjectileMovementComponent Implementation
// ==========================================

void ProjectileMovementComponent::OnAttach()
{
    Velocity = FlightDirection.Normalized() * InitialSpeed;
    m_Age = 0.0f;

    Entity ownerEntity = GetOwnerEntity();
    RigidBody2DComponent *rb = EnsureRigidBody2D(ownerEntity);
    if (rb)
    {
        rb->SetLinearVelocity(Velocity);
    }
}

void ProjectileMovementComponent::UpdateMovement(float dt)
{
    if (!bMovementEnabled || dt <= 0.0f)
        return;

    Entity ownerEntity = GetOwnerEntity();
    RigidBody2DComponent *rb = EnsureRigidBody2D(ownerEntity);
    if (!rb)
        return;

    m_Age += dt;
    if (Lifespan > 0.0f && m_Age >= Lifespan)
    {
        bMovementEnabled = false;
        rb->SetLinearVelocity({0.0f, 0.0f});
        return;
    }

    if (GravityScale > 0.0f)
    {
        Velocity.y -= 9.81f * GravityScale * dt;
    }

    rb->SetLinearVelocity(Velocity);

    if (bRotationFollowsVelocity && Velocity.LengthSquared() > 0.01f)
    {
        float angleRad = Atan2(Velocity.y, Velocity.x);
        Transform.Rotation.Roll = angleRad * (180.0f / 3.14159265f);
    }
}

// ==========================================
// RotationComponent Implementation
// ==========================================

void RotationComponent::UpdateMovement(float dt)
{
    if (!bMovementEnabled || dt <= 0.0f)
        return;

    if (bAutoRotate)
    {
        Transform.Rotation.Roll += RotationSpeed * dt;
        if (Transform.Rotation.Roll > 360.0f)
            Transform.Rotation.Roll -= 360.0f;
    }
    else
    {
        float current = Transform.Rotation.Roll;
        float diff = TargetAngle - current;
        if (Abs(diff) > 0.1f)
        {
            float step = (diff > 0 ? 1.0f : -1.0f) * RotationSpeed * dt;
            if (Abs(step) > Abs(diff))
                step = diff;
            Transform.Rotation.Roll += step;
        }
    }
}


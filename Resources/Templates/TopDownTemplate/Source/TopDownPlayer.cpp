#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "TopDownPlayer.hpp"
#include "TopDownPlayerController.hpp"
#include "TopDownAudio.hpp"

void TopDownPlayer::TakeDamage(float amount)
{
    m_Health = Clamp(m_Health - amount, 0.0f, m_MaxHealth);
}

void TopDownPlayer::ApplyKnockback(const TEVector2 &impulse)
{
    Velocity += impulse;
}

void TopDownPlayer::Update(float dt, const TopDownPlayerController &controller)
{
    float maxSpeed = m_Asset ? m_Asset->GetMaxSpeed() : 280.0f;
    float accel = m_Asset ? m_Asset->GetAcceleration() : 1200.0f;
    float friction = m_Asset ? m_Asset->GetFriction() : 800.0f;

    if (controller.IsDashing())
    {
        float dashMult = m_Asset ? m_Asset->GetDashSpeedMultiplier() : 2.5f;
        maxSpeed *= dashMult;
    }

    TEVector2 moveInput = controller.GetMoveInput();
    if (moveInput.x != 0.0f || moveInput.y != 0.0f)
    {
        m_FacingAngle = Atan2(moveInput.y, moveInput.x);
        Velocity += moveInput * accel * dt;
        float speed = TEVector2::Length(Velocity);
        if (speed > maxSpeed)
        {
            Velocity = (Velocity / speed) * maxSpeed;
        }

        // Footstep cadence while walking (not dashing)
        if (!controller.IsDashing())
        {
            m_FootstepTimer += dt;
            if (m_FootstepTimer >= 0.32f)
            {
                m_FootstepTimer = 0.0f;
                TopDownAudio::PlayFootstepSound(0.35f);
            }
        }
    }
    else
    {
        m_FootstepTimer = 0.0f;
        float speed = TEVector2::Length(Velocity);
        if (speed > 0.0f)
        {
            float drop = friction * dt;
            float newSpeed = (speed > drop) ? (speed - drop) : 0.0f;
            Velocity = (Velocity / speed) * newSpeed;
        }
    }

    Position += Velocity * dt;

    // Expanded 2400x1400 Arena boundary clamp [-1160, 1160] x [-660, 660]
    float halfW = Size.x * 0.5f;
    float halfH = Size.y * 0.5f;
    if (Position.x - halfW < -1160.0f) { Position.x = -1160.0f + halfW; Velocity.x = 0.0f; }
    if (Position.x + halfW >  1160.0f) { Position.x =  1160.0f - halfW; Velocity.x = 0.0f; }
    if (Position.y - halfH < -660.0f)  { Position.y = -660.0f + halfH;  Velocity.y = 0.0f; }
    if (Position.y + halfH >  660.0f)  { Position.y =  660.0f - halfH;  Velocity.y = 0.0f; }
}

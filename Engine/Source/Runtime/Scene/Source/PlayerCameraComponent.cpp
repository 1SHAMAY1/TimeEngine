#include "PreRequisites.h"
#include "PlayerCameraComponent.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "MathUtils.hpp"

PlayerCameraComponent::PlayerCameraComponent() {}

void PlayerCameraComponent::OnAttach()
{
    Entity ownerEntity = GetOwnerEntity();
    if (ownerEntity.IsValid())
    {
        auto *transform = ownerEntity.GetComponent<TransformComponent>();
        if (transform)
        {
            m_CurrentCameraPosition = TEVector2(transform->Transform.Position.x, transform->Transform.Position.y);
        }
    }
}

void PlayerCameraComponent::AddTrauma(float amount)
{
    m_Trauma = Clamp(m_Trauma + amount, 0.0f, 1.0f);
}

void PlayerCameraComponent::TriggerShake(float intensity, float duration, float frequency)
{
    m_ShakeIntensity = intensity;
    m_ShakeDuration = duration;
    m_ShakeTimer = duration;
    m_ShakeFrequency = frequency > 0.0f ? frequency : 25.0f;
}

void PlayerCameraComponent::Deflect(const TEVector2 &deflectionVector, float recoverySpeed)
{
    m_DeflectionOffset.x += deflectionVector.x;
    m_DeflectionOffset.y += deflectionVector.y;
    m_DeflectionRecoverySpeed = recoverySpeed > 0.0f ? recoverySpeed : 10.0f;
}

void PlayerCameraComponent::Tick(float deltaTime)
{
    if (deltaTime <= 0.0f)
        return;

    m_NoiseTime += deltaTime;

    // 1. Follow Owner Target (with optional Deadzone)
    TEVector2 targetPos = FollowOffset;
    Entity ownerEntity = GetOwnerEntity();
    if (bFollowOwner && ownerEntity.IsValid())
    {
        auto *transform = ownerEntity.GetComponent<TransformComponent>();
        if (transform)
        {
            targetPos.x += transform->Transform.Position.x;
            targetPos.y += transform->Transform.Position.y;
        }
    }

    if (bUseDeadzone)
    {
        float halfDeadzoneX = DeadzoneSize.x * 0.5f;
        float halfDeadzoneY = DeadzoneSize.y * 0.5f;

        float deltaX = targetPos.x - m_CurrentCameraPosition.x;
        float deltaY = targetPos.y - m_CurrentCameraPosition.y;

        if (Abs(deltaX) > halfDeadzoneX)
        {
            float excessX = deltaX > 0.0f ? (deltaX - halfDeadzoneX) : (deltaX + halfDeadzoneX);
            m_CurrentCameraPosition.x += excessX * Min(1.0f, SmoothSpeed * deltaTime);
        }

        if (Abs(deltaY) > halfDeadzoneY)
        {
            float excessY = deltaY > 0.0f ? (deltaY - halfDeadzoneY) : (deltaY + halfDeadzoneY);
            m_CurrentCameraPosition.y += excessY * Min(1.0f, SmoothSpeed * deltaTime);
        }
    }
    else
    {
        // Direct Smooth Interpolation
        m_CurrentCameraPosition.x += (targetPos.x - m_CurrentCameraPosition.x) * Min(1.0f, SmoothSpeed * deltaTime);
        m_CurrentCameraPosition.y += (targetPos.y - m_CurrentCameraPosition.y) * Min(1.0f, SmoothSpeed * deltaTime);
    }

    // 2. Viewport Bounds Clamping
    if (bClampToBounds)
    {
        m_CurrentCameraPosition.x = Clamp(m_CurrentCameraPosition.x, MinBounds.x, MaxBounds.x);
        m_CurrentCameraPosition.y = Clamp(m_CurrentCameraPosition.y, MinBounds.y, MaxBounds.y);
    }

    // 3. Trauma Linear Decay
    if (m_Trauma > 0.0f)
    {
        m_Trauma -= TraumaDecayRate * deltaTime;
        if (m_Trauma < 0.0f)
            m_Trauma = 0.0f;
    }

    // 4. Sustained / Harmonic Camera Shake Decay
    if (m_ShakeTimer > 0.0f)
    {
        m_ShakeTimer -= deltaTime;
        if (m_ShakeTimer <= 0.0f)
        {
            m_ShakeIntensity = 0.0f;
            m_ShakeTimer = 0.0f;
        }
    }

    // 5. Deflection Offset Spring Recovery
    if (m_DeflectionOffset.LengthSquared() > 0.00001f)
    {
        m_DeflectionOffset.x -= m_DeflectionOffset.x * Min(1.0f, m_DeflectionRecoverySpeed * deltaTime);
        m_DeflectionOffset.y -= m_DeflectionOffset.y * Min(1.0f, m_DeflectionRecoverySpeed * deltaTime);
    }
}

TEVector2 PlayerCameraComponent::GetCalculatedCameraPosition() const
{
    TEVector2 finalPos = m_CurrentCameraPosition + m_DeflectionOffset;

    // 1. Trauma Shake (Non-linear power-law: Shake = Trauma^2)
    if (m_Trauma > 0.0f)
    {
        float shakeStrength = m_Trauma * m_Trauma * MaxShakeOffset;
        // Harmonic smooth pseudo-noise
        float noiseX = Sin(m_NoiseTime * 37.0f) * Cos(m_NoiseTime * 19.0f);
        float noiseY = Cos(m_NoiseTime * 41.0f) * Sin(m_NoiseTime * 23.0f);

        finalPos.x += noiseX * shakeStrength;
        finalPos.y += noiseY * shakeStrength;
    }

    // 2. Harmonic / Continuous Oscillator Shake
    if (m_ShakeTimer > 0.0f && m_ShakeIntensity > 0.0f)
    {
        float progress = m_ShakeTimer / (m_ShakeDuration > 0.0f ? m_ShakeDuration : 1.0f);
        float currentIntensity = m_ShakeIntensity * progress;

        float oscX = Sin(m_NoiseTime * m_ShakeFrequency * 6.2831853f) * currentIntensity;
        float oscY = Cos(m_NoiseTime * m_ShakeFrequency * 4.7123889f) * currentIntensity;

        finalPos.x += oscX;
        finalPos.y += oscY;
    }

    // 3. Pixel-Perfect Integer Snapping (Eliminates subpixel shimmer on retro pixel art)
    if (bPixelPerfect && PixelsPerUnit > 0.0f)
    {
        finalPos.x = Round(finalPos.x * PixelsPerUnit) / PixelsPerUnit;
        finalPos.y = Round(finalPos.y * PixelsPerUnit) / PixelsPerUnit;
    }

    return finalPos;
}

float PlayerCameraComponent::GetCalculatedCameraRotation() const
{
    float rot = 0.0f;
    if (m_Trauma > 0.0f)
    {
        float rotStrength = m_Trauma * m_Trauma * MaxShakeRotationDegrees;
        float noiseRot = Sin(m_NoiseTime * 29.0f) * Cos(m_NoiseTime * 13.0f);
        rot += noiseRot * rotStrength;
    }
    return rot;
}

float PlayerCameraComponent::GetCurrentShakeOffsetMagnitude() const
{
    float traumaMag = m_Trauma * m_Trauma * MaxShakeOffset;
    float oscMag = (m_ShakeTimer > 0.0f) ? m_ShakeIntensity : 0.0f;
    return Max(traumaMag, oscMag);
}

TEMatrix4 PlayerCameraComponent::CalculateProjection(float aspect) const
{
    float nearPlane = NearClip > 0.0f ? NearClip : 0.1f;
    float farPlane = FarClip > nearPlane ? FarClip : (nearPlane + 1000.0f);

    if (bPerspective)
    {
        float fovRad = Radians(FOV > 0.0f ? FOV : 60.0f);
        return TEMatrix4::Perspective(fovRad, aspect > 0.0f ? aspect : (16.0f / 9.0f), nearPlane, farPlane);
    }
    else
    {
        float ortho = OrthographicSize > 0.0f ? OrthographicSize : 5.0f;
        float halfW = ortho * (aspect > 0.0f ? aspect : (16.0f / 9.0f));
        float halfH = ortho;
        return TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -farPlane, farPlane);
    }
}

TEMatrix4 PlayerCameraComponent::CalculateView(const TEVector &worldPos) const
{
    TEVector2 shakePos = GetCalculatedCameraPosition();
    float shakeRot = GetCalculatedCameraRotation();

    if (bPerspective)
    {
        // For top-down / 2D perspective, camera distance is determined by entity's Transform Z
        float camZ = (Abs(worldPos.z) > 0.0001f) ? worldPos.z : 10.0f;
        TEVector eye(shakePos.x, shakePos.y, camZ);
        TEVector center(shakePos.x, shakePos.y, 0.0f);
        TEVector up(0.0f, 1.0f, 0.0f);
        return TEMatrix4::LookAt(eye, center, up);
    }
    else
    {
        TEMatrix4 view = TEMatrix4::Translate(TEMatrix4(1.0f), TEVector(-shakePos.x, -shakePos.y, -worldPos.z));
        if (Abs(shakeRot) > 0.001f)
        {
            TEQuat rotQ = TEQuat::AngleAxis(Radians(shakeRot), TEVector(0.0f, 0.0f, 1.0f));
            view = rotQ.ToMatrix() * view;
        }
        return view;
    }
}

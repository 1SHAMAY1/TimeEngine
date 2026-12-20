#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS()
class TE_API PlayerCameraComponent : public TComponent
{
public:
    TE_PROPERTY()
    bool bFollowOwner = true;

    TE_PROPERTY()
    float SmoothSpeed = 8.0f;

    TE_PROPERTY()
    TEVector2 FollowOffset = {0.0f, 0.0f};

    TE_PROPERTY()
    float OrthographicSize = 5.0f;

    // 3D & Projection Parameters
    TE_PROPERTY()
    bool bPerspective = false;

    TE_PROPERTY()
    float FOV = 60.0f;

    TE_PROPERTY()
    float NearClip = 0.1f;

    TE_PROPERTY()
    float FarClip = 1000.0f;

    // Deadzone Support
    TE_PROPERTY()
    bool bUseDeadzone = false;

    TE_PROPERTY()
    TEVector2 DeadzoneSize = {2.0f, 2.0f};

    // Pixel-Perfect Snapping
    TE_PROPERTY()
    bool bPixelPerfect = false;

    TE_PROPERTY()
    float PixelsPerUnit = 16.0f;

    // Viewport Bounds Clamping
    TE_PROPERTY()
    bool bClampToBounds = false;

    TE_PROPERTY()
    TEVector2 MinBounds = {-100.0f, -100.0f};

    TE_PROPERTY()
    TEVector2 MaxBounds = {100.0f, 100.0f};

    // Trauma Shake Parameters
    TE_PROPERTY()
    float TraumaDecayRate = 1.2f;

    TE_PROPERTY()
    float MaxShakeOffset = 1.5f;

    TE_PROPERTY()
    float MaxShakeRotationDegrees = 5.0f;

    PlayerCameraComponent();
    virtual ~PlayerCameraComponent() override = default;

    virtual void OnAttach() override;
    virtual void Tick(float deltaTime) override;

    // 1. Trauma-Based Action Shake (Power-law falloff Trauma^2, stackable & clamped <= 1.0)
    void AddTrauma(float amount);
    float GetTrauma() const { return m_Trauma; }
    void SetTrauma(float trauma) { m_Trauma = Clamp(trauma, 0.0f, 1.0f); }

    // 2. Harmonic / Continuous Oscillator Shake (Earthquakes, engine vibrations)
    void TriggerShake(float intensity = 0.5f, float duration = 0.3f, float frequency = 25.0f);

    // 3. Directional Deflection (Recoil kickback with critically-damped spring recovery)
    void Deflect(const TEVector2 &deflectionVector, float recoverySpeed = 10.0f);

    // Camera State Queries
    TEVector2 GetCalculatedCameraPosition() const;
    float GetCalculatedCameraRotation() const;
    float GetCurrentShakeOffsetMagnitude() const;

    TEMatrix4 CalculateProjection(float aspect) const;
    TEMatrix4 CalculateView(const TEVector &worldPos) const;

    inline static const TEString StaticClassName = "PlayerCameraComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    // Trauma Shake State
    float m_Trauma = 0.0f;
    float m_NoiseTime = 0.0f;

    // Sustained / Harmonic Shake State
    float m_ShakeIntensity = 0.0f;
    float m_ShakeTimer = 0.0f;
    float m_ShakeDuration = 0.0f;
    float m_ShakeFrequency = 25.0f;

    // Deflection State
    TEVector2 m_DeflectionOffset = {0.0f, 0.0f};
    float m_DeflectionRecoverySpeed = 10.0f;

    // Position State
    TEVector2 m_CurrentCameraPosition = {0.0f, 0.0f};
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PlayerCameraComponent, "Camera Component")
TE_REGISTER_PROPERTY(PlayerCameraComponent, bool, bFollowOwner, "Follow Owner")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, SmoothSpeed, "Smooth Speed")
TE_REGISTER_PROPERTY(PlayerCameraComponent, TEVector2, FollowOffset, "Follow Offset")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, OrthographicSize, "Orthographic Size")
TE_REGISTER_PROPERTY(PlayerCameraComponent, bool, bPerspective, "Perspective")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, FOV, "Field Of View")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, NearClip, "Near Clip")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, FarClip, "Far Clip")
TE_REGISTER_PROPERTY(PlayerCameraComponent, bool, bUseDeadzone, "Use Deadzone")
TE_REGISTER_PROPERTY(PlayerCameraComponent, TEVector2, DeadzoneSize, "Deadzone Size")
TE_REGISTER_PROPERTY(PlayerCameraComponent, bool, bPixelPerfect, "Pixel Perfect")
TE_REGISTER_PROPERTY(PlayerCameraComponent, float, PixelsPerUnit, "Pixels Per Unit")
TE_REGISTER_PROPERTY(PlayerCameraComponent, bool, bClampToBounds, "Clamp To Bounds")
TE_REGISTER_PROPERTY(PlayerCameraComponent, TEVector2, MinBounds, "Min Bounds")
TE_REGISTER_PROPERTY(PlayerCameraComponent, TEVector2, MaxBounds, "Max Bounds")
TE_REGISTER_PRESET(PlayerCamera, "Main Camera", "Camera",
                  [](EntityID id, EntityManager *em) { em->AddComponent<PlayerCameraComponent>(id); })
#endif

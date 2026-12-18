#pragma once

#include "PreRequisites.h"
#include "PlayerBase.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"
#include "TopDownPlayerAsset.hpp"

class TopDownPlayer : public PlayerBase
{
public:
    GENERATED_BODY(TopDownPlayer)

    virtual TEString GetClassName() const override { return StaticClassName; }

    TopDownPlayer() = default;
    virtual ~TopDownPlayer() override = default;

    void SetAsset(TERef<TopDownPlayerAsset> asset) { m_Asset = asset; }
    TERef<TopDownPlayerAsset> GetAsset() const { return m_Asset; }

    TEVector2 Position = TEVector2(0.0f, -180.0f);
    TEVector2 Velocity = TEVector2(0.0f, 0.0f);
    TEVector2 Size = TEVector2(48.0f, 48.0f);

    virtual void Update(float dt) override {}
    void Update(float dt, const class TopDownPlayerController &controller);

    void TakeDamage(float amount);
    void ApplyKnockback(const TEVector2 &impulse);

    float GetHealth() const { return m_Health; }
    float GetMaxHealth() const { return m_MaxHealth; }
    float GetFacingAngle() const { return m_FacingAngle; }

private:
    TERef<TopDownPlayerAsset> m_Asset;
    float m_Health = 100.0f;
    float m_MaxHealth = 100.0f;
    float m_FootstepTimer = 0.0f;
    float m_FacingAngle = 0.0f;
};

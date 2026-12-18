#pragma once

#include "PreRequisites.h"
#include "DataAsset.hpp"

class TopDownHazardAsset : public DataAsset
{
public:
    TopDownHazardAsset();
    virtual ~TopDownHazardAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownHazardAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown Hazard Asset: Configures hazard pylon damage, pulse frequency, knockback, and color.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tehazard"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    float GetDamage() const { return m_Damage; }
    void SetDamage(float damage) { m_Damage = damage; }

    float GetKnockbackImpulse() const { return m_KnockbackImpulse; }
    void SetKnockbackImpulse(float impulse) { m_KnockbackImpulse = impulse; }

    float GetRadius() const { return m_Radius; }
    void SetRadius(float radius) { m_Radius = radius; }

    float GetPulseRate() const { return m_PulseRate; }
    void SetPulseRate(float rate) { m_PulseRate = rate; }

    const TEColor &GetColor() const { return m_Color; }
    void SetColor(const TEColor &color) { m_Color = color; }

private:
    float m_Damage = 20.0f;
    float m_KnockbackImpulse = 450.0f;
    float m_Radius = 45.0f;
    float m_PulseRate = 1.8f;
    TEColor m_Color = TEColor(0.9f, 0.2f, 0.2f, 1.0f); // Crimson Red
};

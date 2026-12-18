#pragma once
#include "PreRequisites.h"
#include "PlayerAsset.hpp"

class TopDownPlayerAsset : public PlayerAsset
{
public:
    TopDownPlayerAsset();
    virtual ~TopDownPlayerAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownPlayerAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown Player Asset: Defines top-down player physics, speed, acceleration, and dash mechanics.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tetopdownplayer"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    float GetDashSpeedMultiplier() const { return m_DashSpeedMultiplier; }
    void SetDashSpeedMultiplier(float mult) { m_DashSpeedMultiplier = mult; }

    float GetDashDuration() const { return m_DashDuration; }
    void SetDashDuration(float dur) { m_DashDuration = dur; }

    float GetDashCooldown() const { return m_DashCooldown; }
    void SetDashCooldown(float cd) { m_DashCooldown = cd; }

private:
    float m_DashSpeedMultiplier = 2.5f;
    float m_DashDuration = 0.2f;
    float m_DashCooldown = 0.75f;
};

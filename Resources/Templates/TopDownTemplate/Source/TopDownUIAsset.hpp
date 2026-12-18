#pragma once

#include "PreRequisites.h"
#include "UIAsset.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

class TopDownUIAsset : public UIAsset
{
public:
    TopDownUIAsset();
    TopDownUIAsset(const TEString &name);
    virtual ~TopDownUIAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownUIAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown UI Asset: Defines the visual layout and customizable properties for the in-game HUD.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tetopdownui"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    // ── UI Construction ───────────────────────────────────────────────────
    void BuildDefaultHUDLayout();

    // ── Variable Exposure & Styling ──────────────────────────────────────
    const TEVector2 &GetHUDPosition() const { return m_HUDPosition; }
    void SetHUDPosition(const TEVector2 &pos) { m_HUDPosition = pos; }

    const TEVector2 &GetHUDSize() const { return m_HUDSize; }
    void SetHUDSize(const TEVector2 &size) { m_HUDSize = size; }

    const TEColor &GetHealthBarColor() const { return m_HealthBarColor; }
    void SetHealthBarColor(const TEColor &col) { m_HealthBarColor = col; }

    const TEColor &GetStaminaBarColor() const { return m_StaminaBarColor; }
    void SetStaminaBarColor(const TEColor &col) { m_StaminaBarColor = col; }

    const TEColor &GetBackgroundColor() const { return m_BackgroundColor; }
    void SetBackgroundColor(const TEColor &col) { m_BackgroundColor = col; }

    float GetBorderThickness() const { return m_BorderThickness; }
    void SetBorderThickness(float thickness) { m_BorderThickness = thickness; }

    const TEString &GetScorePrefix() const { return m_ScorePrefix; }
    void SetScorePrefix(const TEString &prefix) { m_ScorePrefix = prefix; }

private:
    TEVector2 m_HUDPosition = {20.0f, 20.0f};
    TEVector2 m_HUDSize = {360.0f, 110.0f};
    TEColor m_HealthBarColor = TEColor(0.2f, 0.85f, 0.3f, 1.0f);  // Emerald Green
    TEColor m_StaminaBarColor = TEColor(0.2f, 0.7f, 1.0f, 1.0f); // Cyan
    TEColor m_BackgroundColor = TEColor(0.1f, 0.12f, 0.18f, 0.88f);
    float m_BorderThickness = 2.0f;
    TEString m_ScorePrefix = "Score: ";
};

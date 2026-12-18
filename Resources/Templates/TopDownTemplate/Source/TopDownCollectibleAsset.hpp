#pragma once

#include "PreRequisites.h"
#include "DataAsset.hpp"

class TopDownCollectibleAsset : public DataAsset
{
public:
    TopDownCollectibleAsset();
    virtual ~TopDownCollectibleAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownCollectibleAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown Collectible Asset: Configures shard score value, color, bobbing animation, and radius.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tecollectible"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    int32_t GetScoreValue() const { return m_ScoreValue; }
    void SetScoreValue(int32_t val) { m_ScoreValue = val; }

    float GetBobbingSpeed() const { return m_BobbingSpeed; }
    void SetBobbingSpeed(float speed) { m_BobbingSpeed = speed; }

    float GetBobbingHeight() const { return m_BobbingHeight; }
    void SetBobbingHeight(float height) { m_BobbingHeight = height; }

    float GetRadius() const { return m_Radius; }
    void SetRadius(float radius) { m_Radius = radius; }

    const TEColor &GetColor() const { return m_Color; }
    void SetColor(const TEColor &color) { m_Color = color; }

private:
    int32_t m_ScoreValue = 100;
    float m_BobbingSpeed = 3.5f;
    float m_BobbingHeight = 6.0f;
    float m_Radius = 20.0f;
    TEColor m_Color = TEColor(0.95f, 0.85f, 0.2f, 1.0f); // Bright Gold
};

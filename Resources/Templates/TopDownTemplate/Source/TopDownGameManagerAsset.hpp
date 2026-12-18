#pragma once
#include "PreRequisites.h"
#include "GameManagerAsset.hpp"

class TopDownGameManagerAsset : public GameManagerAsset
{
public:
    TopDownGameManagerAsset();
    virtual ~TopDownGameManagerAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownGameManagerAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown Game Manager Asset: Configures top-down arena bounds, obstacle layout, and spawns.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tetopdowngamemanager"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    const TEVector2 &GetArenaSize() const { return m_ArenaSize; }
    void SetArenaSize(const TEVector2 &size) { m_ArenaSize = size; }

private:
    TEVector2 m_ArenaSize = {1100.0f, 600.0f};
};

#pragma once
#include "PreRequisites.h"
#include "PlayerControllerAsset.hpp"

class TopDownPlayerControllerAsset : public PlayerControllerAsset
{
public:
    TopDownPlayerControllerAsset();
    virtual ~TopDownPlayerControllerAsset() override = default;

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "TopDownPlayerControllerAsset";
        return s_Type;
    }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "TopDown Player Controller Asset: Configures top-down input mapping context and response thresholds.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tetopdowncontroller"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;
};

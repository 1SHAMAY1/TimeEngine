#pragma once

#include "TEDataTable.hpp"
#include "RichTextDataAsset.hpp"

class RichTextTable : public TEDataTable
{
public:
    RichTextTable();
    RichTextTable(const TEString &name);
    virtual ~RichTextTable() = default;

    virtual TEString GetDefaultIconPath() const override
    {
        return "Plugins/Experimental/RichTextPlugin/Resources/Icons/PluginIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;

    // Style Helpers
    RichTextStyle GetStyle(const TEString &styleName, const RichTextStyle &fallbackStyle = RichTextStyle{}) const;
    void SetStyle(const TEString &styleName, const RichTextStyle &style);
    bool HasStyle(const TEString &styleName) const;
};

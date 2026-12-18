#pragma once

#include "SaveGame.hpp"
#include "AssetEditor.hpp"
#include "Widgets/UICodeEdit.hpp"

class TE_API SaveGameAssetEditor : public AssetEditor
{
public:
    SaveGameAssetEditor();
    virtual ~SaveGameAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SaveGame"; }
    virtual TEString GetAssetExtension() const override { return ".tesave"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tesave"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "SaveGame Asset: Configures persistent variables, world snapshots, and save/load scripting.";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    UICodeEdit m_CodeEdit;
    TEString m_LastLoadedPath = "";
};

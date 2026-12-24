#pragma once
#include "DataAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API SpriteAssetEditor : public DataAssetEditor
{
public:
    virtual ~SpriteAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "Sprite"; }
    virtual TEString GetAssetCategory() const override { return "2D Art"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Sprite asset with custom UV boundaries and colliders";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "Sprite: " + name + "\nTexture: \nU0: 0.0\nV0: 0.0\nU1: 1.0\nV1: 1.0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    struct SpriteTabState
    {
        float Zoom = 1.0f;
        int ViewMode = 0; // 0 = Preview, 1 = Pivot Tool, 2 = Collider Editor
        int DraggedVertexIdx = -1;
    };
    TEMap<TEString, SpriteTabState> m_TabStates;
};

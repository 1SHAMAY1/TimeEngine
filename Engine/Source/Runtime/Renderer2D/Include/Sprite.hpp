#pragma once

#include "PreRequisites.h"
#include "AssetManager.hpp"

// Handle-backed Sprite asset descriptor (decoupled from OOP Asset base).
// Tracked in AssetWorld ECS chunks via AssetPayloadRef<Sprite>.
TE_CLASS()
class TE_API Sprite
{
public:
    GENERATED_BODY(Sprite)

    Sprite() = default;
    virtual ~Sprite() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    AssetHandle GetTextureHandle() const { return m_TextureHandle; }
    void SetTextureHandle(AssetHandle handle);

    const TEString &GetTexturePath() const { return m_TexturePath; }
    void SetTexturePath(const TEString &path);

    TERef<class Texture> GetTexture() const { return m_Texture; }

    void GetUVs(float32 &u0, float32 &v0, float32 &u1, float32 &v1) const
    {
        u0 = m_U0;
        v0 = m_V0;
        u1 = m_U1;
        v1 = m_V1;
    }
    void SetUVs(float32 u0, float32 v0, float32 u1, float32 v1)
    {
        m_U0 = u0;
        m_V0 = v0;
        m_U1 = u1;
        m_V1 = v1;
    }

    void GetPivot(float32 &px, float32 &py) const
    {
        px = m_PivotX;
        py = m_PivotY;
    }
    void SetPivot(float32 px, float32 py)
    {
        m_PivotX = px;
        m_PivotY = py;
    }

    float32 GetPixelsPerUnit() const { return m_PixelsPerUnit; }
    void SetPixelsPerUnit(float32 ppu) { m_PixelsPerUnit = (ppu > 0.0f) ? ppu : 16.0f; }

    const TEArray<TEVector2> &GetCustomColliderPoints() const { return m_CustomColliderPoints; }
    TEArray<TEVector2> &GetCustomColliderPoints() { return m_CustomColliderPoints; }
    void SetCustomColliderPoints(const TEArray<TEVector2> &pts) { m_CustomColliderPoints = pts; }

    void GenerateAutoContourCollider(float32 alphaThreshold = 0.1f);

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

private:
    AssetHandle m_TextureHandle = NullAssetHandle;
    TEString m_Name = "New Sprite";
    TEString m_TexturePath;
    TERef<class Texture> m_Texture;

    float32 m_U0 = 0.0f, m_V0 = 0.0f, m_U1 = 1.0f, m_V1 = 1.0f;
    float32 m_PivotX = 0.5f, m_PivotY = 0.5f;
    float32 m_PixelsPerUnit = 16.0f;

    TEArray<TEVector2> m_CustomColliderPoints;
};

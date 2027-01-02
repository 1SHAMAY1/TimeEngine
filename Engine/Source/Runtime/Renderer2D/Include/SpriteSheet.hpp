#pragma once

#include "PreRequisites.h"
#include "AssetManager.hpp"

struct SubFrame
{
    TEString Name;
    uint32 Index = 0;
    uint32 X = 0;
    uint32 Y = 0;
    uint32 Width = 32;
    uint32 Height = 32;
    float32 U0 = 0.0f;
    float32 V0 = 0.0f;
    float32 U1 = 1.0f;
    float32 V1 = 1.0f;
};

struct AnimSequence
{
    TEString Name = "Default";
    float32 FPS = 12.0f;
    bool Loop = true;
    TEArray<uint32> FrameIndices;
};

// Handle-backed SpriteSheet asset descriptor (decoupled from OOP Asset base).
// Tracked in AssetWorld ECS chunks via AssetPayloadRef<SpriteSheet>.
TE_CLASS()
class TE_API SpriteSheet
{
public:
    GENERATED_BODY(SpriteSheet)

    SpriteSheet() = default;
    virtual ~SpriteSheet() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    AssetHandle GetTextureHandle() const { return m_TextureHandle; }
    void SetTextureHandle(AssetHandle handle);

    const TEString &GetTexturePath() const { return m_TexturePath; }
    void SetTexturePath(const TEString &path);

    TERef<class Texture> GetTexture() const { return m_Texture; }

    uint32 GetCellWidth() const { return m_CellWidth; }
    uint32 GetCellHeight() const { return m_CellHeight; }
    uint32 GetPaddingX() const { return m_PaddingX; }
    uint32 GetPaddingY() const { return m_PaddingY; }
    uint32 GetOffsetX() const { return m_OffsetX; }
    uint32 GetOffsetY() const { return m_OffsetY; }

    void SetGridSettings(uint32 cellW, uint32 cellH, uint32 padX = 0, uint32 padY = 0, uint32 offX = 0,
                         uint32 offY = 0);

    const TEArray<SubFrame> &GetSubFrames() const { return m_SubFrames; }
    TEArray<SubFrame> &GetSubFrames() { return m_SubFrames; }
    void SetSubFrames(const TEArray<SubFrame> &frames) { m_SubFrames = frames; }

    const TEArray<AnimSequence> &GetAnimations() const { return m_Animations; }
    TEArray<AnimSequence> &GetAnimations() { return m_Animations; }
    void SetAnimations(const TEArray<AnimSequence> &anims) { m_Animations = anims; }

    void SliceGrid();
    void SliceAutoAlpha(float32 alphaThreshold = 0.05f);

    void AddAnimation(const TEString &name);
    void RemoveAnimation(size_t index);

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

private:
    AssetHandle m_TextureHandle = NullAssetHandle;
    TEString m_Name = "New Sprite Sheet";
    TEString m_TexturePath;
    TERef<class Texture> m_Texture;

    uint32 m_CellWidth = 32;
    uint32 m_CellHeight = 32;
    uint32 m_PaddingX = 0;
    uint32 m_PaddingY = 0;
    uint32 m_OffsetX = 0;
    uint32 m_OffsetY = 0;

    TEArray<SubFrame> m_SubFrames;
    TEArray<AnimSequence> m_Animations;
};

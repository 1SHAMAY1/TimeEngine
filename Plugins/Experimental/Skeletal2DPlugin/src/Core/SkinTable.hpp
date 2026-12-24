#pragma once

#include "GameplayUtils.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

enum class AttachmentType
{
    Region, // Single quad sprite
    Mesh    // Deformable skinned mesh with vertex weights
};

struct VertexWeight
{
    int BoneIndex = 0;
    float Weight = 1.0f;
    TEVector2 Offset = {0.0f, 0.0f}; // Position in bone's local space
};

struct SkinVertex
{
    TEVector2 RestPosition = {0.0f, 0.0f};
    TEVector2 DeformedPosition = {0.0f, 0.0f};
    TEVector2 UV = {0.0f, 0.0f};
    TEColor Color = TEColor::White();
    TEArray<VertexWeight> Weights;
};

struct SkinAttachment
{
    TEString Name;
    AttachmentType Type = AttachmentType::Region;
    TEString Path; // Texture or atlas region name
    TERef<::Texture> Texture = nullptr;

    // Region Quad Parameters (when Type == Region)
    TEVector2 Offset = {0.0f, 0.0f};
    TEVector2 Size = {100.0f, 100.0f};
    float Rotation = 0.0f;
    TEVector2 Scale = {1.0f, 1.0f};
    TEColor Color = TEColor::White();

    // Deformable Mesh Geometry (when Type == Mesh)
    TEArray<SkinVertex> Vertices;
    TEArray<uint32_t> Indices;
    TEArray<TEVector2> UVs;
};

struct SkinSlot
{
    int Index = 0;
    TEString Name;
    int BoneIndex = 0;
    int DrawOrder = 0;
    TEColor Color = TEColor::White();
    TEString ActiveAttachmentName;
    TEMap<TEString, SkinAttachment> Attachments;
};

struct SkinData
{
    TEString Name = "default";
    TEMap<TEString, SkinSlot> Slots;
};

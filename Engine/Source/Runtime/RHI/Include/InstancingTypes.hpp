#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "MathUtils.hpp"

enum class InstanceMode : uint8
{
    Auto = 0,
    CPU = 1,
    GPU = 2
};

// Compact 24-byte 2D instance transform (position + Z rotation radians + XY scale).
// Avoids sending a 64-byte 4x4 matrix per 2D instance; reconstructed in the vertex shader.
struct InstanceTransform2D
{
    TEVector Position = TEVector(0.0f, 0.0f, 0.0f);
    float Rotation = 0.0f;
    TEVector2 Scale = TEVector2(1.0f, 1.0f);

    static InstanceTransform2D FromTRS(const TEVector &position, float rotationRadians, const TEVector2 &scale)
    {
        InstanceTransform2D out;
        out.Position = position;
        out.Rotation = rotationRadians;
        out.Scale = scale;
        return out;
    }

    static InstanceTransform2D FromTRS(const TEVector2 &position, float rotationRadians, const TEVector2 &scale)
    {
        return FromTRS(TEVector(position.x, position.y, 0.0f), rotationRadians, scale);
    }

    static InstanceTransform2D FromMatrix(const TEMatrix4 &m)
    {
        InstanceTransform2D out;
        out.Position = TEVector(m[3].x, m[3].y, m[3].z);
        const float sx = Sqrt(m[0].x * m[0].x + m[0].y * m[0].y);
        const float sy = Sqrt(m[1].x * m[1].x + m[1].y * m[1].y);
        out.Scale = TEVector2(sx, sy);
        out.Rotation = (sx > 1e-6f) ? Atan2(m[0].y, m[0].x) : 0.0f;
        return out;
    }
};

// Full 64-byte 3D instance transform ready for future Renderer3D mesh instancing.
struct InstanceTransform3D
{
    TEMatrix4 Model = TEMatrix4(1.0f);

    static InstanceTransform3D FromMatrix(const TEMatrix4 &model)
    {
        InstanceTransform3D out;
        out.Model = model;
        return out;
    }
};

// Per-instance payload for 2D instanced quads (tilemaps, sprites, particles, foliage).
// Layout bound to vertex stream slot 1 with InstanceDivisor = 1.
struct QuadInstanceData2D
{
    TEVector Position = TEVector(0.0f, 0.0f, 0.0f);       // 12 B
    float Rotation = 0.0f;                                //  4 B (16)
    TEVector2 Scale = TEVector2(1.0f, 1.0f);              //  8 B (24)
    TEVector4 Color = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);  // 16 B (40)
    TEVector4 UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f); // 16 B (56)
    float TexIndex = 0.0f;                                //  4 B (60)
    float TilingFactor = 1.0f;                            //  4 B (64)
    int32 EntityID = -1;                                  //  4 B (68)
    float _Pad = 0.0f;                                    //  4 B (72)

    void SetTransform(const InstanceTransform2D &t)
    {
        Position = t.Position;
        Rotation = t.Rotation;
        Scale = t.Scale;
    }
};

// Per-instance payload for GPU-instanced SDF circles (particles, debug gizmos, markers).
struct CircleInstanceData2D
{
    TEVector Position = TEVector(0.0f, 0.0f, 0.0f);      // 12 B
    float Radius = 0.5f;                                 //  4 B (16)
    TEVector4 Color = TEVector4(1.0f, 1.0f, 1.0f, 1.0f); // 16 B (32)
    int32 EntityID = -1;                                 //  4 B (36)
};

// Per-instance payload for future Renderer3D instanced meshes (16-byte aligned).
struct MeshInstanceData3D
{
    InstanceTransform3D Transform;                       // 64 B
    TEVector4 Color = TEVector4(1.0f, 1.0f, 1.0f, 1.0f); // 16 B (80)
    uint32 MaterialIndex = 0;                            //  4 B (84)
    int32 EntityID = -1;                                 //  4 B (88)
    float _Pad0 = 0.0f;                                  //  4 B (92)
    float _Pad1 = 0.0f;                                  //  4 B (96)
};

struct InstanceStats
{
    uint32 CPUInstanceCount = 0;
    uint32 GPUInstanceCount = 0;
    uint32 InstancedDrawCalls = 0;
};

// Reusable CPU staging buffer with dirty tracking for static or semi-static instanced groups
// (e.g., TilemapComponent chunks, foliage patches, future 3D static prop clusters).
template <typename TInstance> class InstanceBufferData
{
public:
    void Reserve(size_t capacity) { m_Instances.Reserve(capacity); }

    void Add(const TInstance &instance)
    {
        m_Instances.Add(instance);
        m_Dirty = true;
    }

    void Clear()
    {
        if (!m_Instances.IsEmpty())
        {
            m_Instances.Empty();
            m_Dirty = true;
        }
    }

    const TInstance *GetData() const { return m_Instances.GetData(); }
    TInstance *GetData() { return m_Instances.GetData(); }
    uint32 GetCount() const { return TECast<uint32>(m_Instances.Num()); }
    uint32 GetByteSize() const { return TECast<uint32>(m_Instances.Num() * sizeof(TInstance)); }
    bool IsEmpty() const { return m_Instances.IsEmpty(); }

    bool IsDirty() const { return m_Dirty; }
    void MarkDirty() { m_Dirty = true; }
    void ClearDirty() { m_Dirty = false; }

private:
    TEArray<TInstance> m_Instances;
    bool m_Dirty = true;
};

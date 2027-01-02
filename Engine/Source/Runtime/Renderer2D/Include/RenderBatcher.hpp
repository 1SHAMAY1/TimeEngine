#pragma once

#include "PreRequisites.h"
#include "InstancingTypes.hpp"
#include "Material.hpp"
#include "VertexArray.hpp"
#include "VertexBuffer.hpp"
#include "IndexBuffer.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"

struct QuadVertex;

struct TriangleVertex
{
    TEVector Position;
    TEVector4 Color;
};

struct BatchDrawCommand
{
    TERef<VertexArray> vertexArray;
    TERef<Material> material;
    TEMatrix4 transform;
    TEColor color = TEColor::White();
    uint32_t indexCount = 0;
    uint32_t instanceCount = 1; // > 1 triggers RenderCommand::DrawIndexedInstanced
    int blendMode = 0;          // 0 = Normal, 1 = Additive, 2 = Multiplicative
};

class RenderBatcher
{
public:
    struct Stats
    {
        uint32_t DrawCalls = 0;
        uint32_t QuadCount = 0;
        uint32_t CPUQuadCount = 0;
        uint32_t GPUInstanceCount = 0;
        uint32_t InstancedDrawCalls = 0;
        uint32_t CircleCount = 0;
        uint32_t TriangleCount = 0;
    };

    RenderBatcher();
    ~RenderBatcher();

    void Init();
    void Shutdown();

    void Begin();
    void End();
    void Flush();

    void Submit(const TERef<VertexArray> &vao, const TERef<Material> &material, const TEMatrix4 &transform,
                uint32_t indexCount, int blendMode = 0, const TEColor &color = TEColor::White());
    void SubmitInstanced(const TERef<VertexArray> &vao, uint32_t indexCount, const TERef<Material> &material,
                         uint32_t instanceCount, int blendMode = 0, const TEColor &color = TEColor::White());

    // CPU batched quad API (existing fast-path for small/mixed batches)
    void DrawQuad(const TEMatrix4 &transform, const TEVector4 &color, int entityID = -1);
    void DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor,
                  const TEVector4 &tintColor, int entityID = -1);
    void DrawQuadSubRect(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                         const TEVector4 &tintColor, int entityID = -1);
    void DrawTexturedQuadCorners(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                 const TEVector4 &c0, const TEVector4 &c1, const TEVector4 &c2, const TEVector4 &c3,
                                 const TEVector2 &uv0, const TEVector2 &uv1, const TEVector2 &uv2, const TEVector2 &uv3,
                                 const TERef<Texture> &texture = nullptr, int entityID = -1);

    // GPU instanced 2D API
    void DrawQuadInstanced(const QuadInstanceData2D &instance, const TERef<Texture> &texture = nullptr);
    void DrawInstancedQuads(const QuadInstanceData2D *instances, uint32_t count,
                            const TERef<Texture> &texture = nullptr);
    void DrawCircleInstanced(const CircleInstanceData2D &instance);
    void DrawInstancedCircles(const CircleInstanceData2D *instances, uint32_t count);

    // Dynamic CPU triangle batch (eliminates per-triangle VAO/VBO/IBO allocation)
    void DrawTriangle(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector4 &color);

    void SetViewProjection(const TEMatrix4 &viewProjection) { m_ViewProjection = viewProjection; }

    void SetInstanceMode(InstanceMode mode) { m_InstanceMode = mode; }
    InstanceMode GetInstanceMode() const { return m_InstanceMode; }
    void SetGPUInstanceThreshold(uint32_t threshold) { m_GPUInstanceThreshold = threshold; }
    uint32_t GetGPUInstanceThreshold() const { return m_GPUInstanceThreshold; }

    void ResetStats() { m_Stats = Stats(); }
    Stats GetStats() const { return m_Stats; }

private:
    void EnsureQuadBatch();
    void EnsureUnitQuad();
    void EnsureInstancedQuadBatch();
    void EnsureInstancedCircleBatch();
    void StartBatch();
    void NextBatch();
    void FlushCPUQuads();
    void FlushGPUQuadInstances();
    void FlushGPUCircleInstances();
    void FlushTriangles();
    float ResolveTextureSlot(const TERef<Texture> &texture);

private:
    static const size_t MaxQuads = 4096;
    static const size_t MaxVertices = MaxQuads * 4;
    static const size_t MaxIndices = MaxQuads * 6;
    static const size_t MaxTextureSlots = 16; // Aligned with u_Textures[16] across all shaders
    static const size_t MaxInstances = 8192;
    static const size_t MaxTriangles = 2048;

    InstanceMode m_InstanceMode = InstanceMode::Auto;
    uint32_t m_GPUInstanceThreshold = 16;

    // CPU quad batch (lazily allocated on first CPU draw)
    TERef<VertexArray> m_QuadVA;
    TERef<VertexBuffer> m_QuadVB;
    TERef<Shader> m_QuadShader;
    TERef<Texture> m_WhiteTexture;

    uint32_t m_QuadIndexCount = 0;
    TEArray<QuadVertex> m_QuadVertexBuffer;
    QuadVertex *m_QuadVertexBufferBase = nullptr;
    QuadVertex *m_QuadVertexBufferPtr = nullptr;

    // GPU instanced quad path (slot 0 = unit quad, slot 1 = QuadInstanceData2D)
    TERef<VertexArray> m_InstancedQuadVA;
    TERef<VertexBuffer> m_UnitQuadVB;
    TERef<IndexBuffer> m_UnitQuadIB;
    TERef<VertexBuffer> m_QuadInstanceVB;
    TERef<Shader> m_InstancedQuadShader;
    TEArray<QuadInstanceData2D> m_QuadInstances;

    // GPU instanced SDF circle path (slot 0 = unit quad, slot 1 = CircleInstanceData2D)
    TERef<VertexArray> m_InstancedCircleVA;
    TERef<VertexBuffer> m_CircleInstanceVB;
    TERef<Shader> m_InstancedCircleShader;
    TEArray<CircleInstanceData2D> m_CircleInstances;

    // Reserved for future standalone triangle path (unallocated while DrawTriangle shares quad batch)
    TERef<VertexArray> m_TriangleVA;
    TERef<VertexBuffer> m_TriangleVB;
    TERef<Shader> m_TriangleShader;
    TEArray<TriangleVertex> m_TriangleVertices;

    TEArray<TERef<Texture>> m_TextureSlots;
    uint32_t m_TextureSlotIndex = 1; // 0 = white texture

    TEVector4 m_QuadVertexPositions[4];

    TEArray<BatchDrawCommand> m_DrawCommands;
    TEMatrix4 m_ViewProjection = TEMatrix4(1.0f);
    Stats m_Stats;
};

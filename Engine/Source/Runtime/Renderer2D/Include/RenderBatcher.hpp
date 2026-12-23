#pragma once

#include "PreRequisites.h"
#include "Material.hpp"
#include "VertexArray.hpp"
#include "VertexBuffer.hpp"
#include "IndexBuffer.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"

struct QuadVertex;

struct BatchDrawCommand
{
    TERef<VertexArray> vertexArray;
    TERef<Material> material;
    TEMatrix4 transform;
    TEColor color = TEColor::White();
    uint32_t indexCount;
    int blendMode = 0; // 0 = Normal, 1 = Additive, 2 = Multiplicative
};

class RenderBatcher
{
public:
    struct Stats
    {
        uint32_t DrawCalls = 0;
        uint32_t QuadCount = 0;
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

    void DrawQuad(const TEMatrix4 &transform, const TEVector4 &color, int entityID = -1);
    void DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor,
                  const TEVector4 &tintColor, int entityID = -1);
    void DrawQuadSubRect(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                         const TEVector4 &tintColor, int entityID = -1);

    void SetViewProjection(const TEMatrix4 &viewProjection) { m_ViewProjection = viewProjection; }

    void ResetStats() { m_Stats = Stats(); }
    Stats GetStats() const { return m_Stats; }

private:
    void StartBatch();
    void NextBatch();

private:
    static const size_t MaxQuads = 20000;
    static const size_t MaxVertices = MaxQuads * 4;
    static const size_t MaxIndices = MaxQuads * 6;
    static const size_t MaxTextureSlots = 32;

    TERef<VertexArray> m_QuadVA;
    TERef<VertexBuffer> m_QuadVB;
    TERef<Shader> m_QuadShader;
    TERef<Texture> m_WhiteTexture;

    uint32_t m_QuadIndexCount = 0;
    TEArray<QuadVertex> m_QuadVertexBuffer;
    QuadVertex *m_QuadVertexBufferBase = nullptr;
    QuadVertex *m_QuadVertexBufferPtr = nullptr;

    TEArray<TERef<Texture>> m_TextureSlots;
    uint32_t m_TextureSlotIndex = 1; // 0 = white texture

    TEVector4 m_QuadVertexPositions[4];

    TEArray<BatchDrawCommand> m_DrawCommands;
    TEMatrix4 m_ViewProjection = TEMatrix4(1.0f);
    Stats m_Stats;
};

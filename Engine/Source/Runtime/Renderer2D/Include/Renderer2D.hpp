#pragma once

#include "RenderBatcher.hpp"
#include "RenderPackets.hpp"
#include "Renderer.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"

struct QuadVertex
{
    TEVector Position;
    TEVector4 Color;
    TEVector2 TexCoord;
    float TexIndex = 0.0f;
    float TilingFactor = 1.0f;
    int EntityID = -1;
};

class TE_API Renderer2D : public Renderer
{
public:
    struct Statistics
    {
        uint32_t DrawCalls = 0;
        uint32_t QuadCount = 0;
        uint32_t CPUQuadCount = 0;
        uint32_t GPUInstanceCount = 0;
        uint32_t InstancedDrawCalls = 0;
        uint32_t CircleCount = 0;
        uint32_t TriangleCount = 0;

        uint32_t GetTotalVertexCount() const { return QuadCount * 4; }
        uint32_t GetTotalIndexCount() const { return QuadCount * 6; }
    };

    static TERef<Renderer2D> Create();
    Renderer2D();
    virtual ~Renderer2D() override;

    void BeginFrame(const TEMatrix4 &viewProjection) override;
    void Submit(const TERef<VertexArray> &vao, const TERef<Material> &material, const TEMatrix4 &transform,
                uint32_t indexCount) override;
    void EndFrame() override;
    void Flush() override;

    // Primitives
    void DrawQuad(const TEVector2 &position, const TEVector2 &size, const TEColor &color);
    void DrawQuad(const TEVector &position, const TEVector2 &size, const TEColor &color);
    void DrawQuad(const TEVector2 &position, const TEVector2 &size, const TERef<Texture> &texture,
                  float tilingFactor = 1.0f, const TEColor &tintColor = TEColor::White());
    void DrawQuad(const TEVector &position, const TEVector2 &size, const TERef<Texture> &texture,
                  float tilingFactor = 1.0f, const TEColor &tintColor = TEColor::White());
    void DrawQuad(const TEMatrix4 &transform, const TEColor &color, int entityID = -1);
    void DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor = 1.0f,
                  const TEColor &tintColor = TEColor::White(), int entityID = -1);

    // Rotated Quads
    void DrawRotatedQuad(const TEVector2 &position, const TEVector2 &size, float rotation, const TEColor &color);
    void DrawRotatedQuad(const TEVector &position, const TEVector2 &size, float rotation, const TEColor &color);
    void DrawRotatedQuad(const TEVector2 &position, const TEVector2 &size, float rotation,
                         const TERef<Texture> &texture, float tilingFactor = 1.0f,
                         const TEColor &tintColor = TEColor::White());
    void DrawRotatedQuad(const TEVector &position, const TEVector2 &size, float rotation, const TERef<Texture> &texture,
                         float tilingFactor = 1.0f, const TEColor &tintColor = TEColor::White());

    // Sub-Rect (Atlas / Tilemap / SpriteSheet) Quads
    void DrawQuadSubRect(const TEVector2 &position, const TEVector2 &size, const TERef<Texture> &texture,
                         const TEVector4 &uvRect, const TEColor &tintColor = TEColor::White(), int entityID = -1);
    void DrawRotatedQuadSubRect(const TEVector2 &position, const TEVector2 &size, float rotation,
                                const TERef<Texture> &texture, const TEVector4 &uvRect,
                                const TEColor &tintColor = TEColor::White(), int entityID = -1);

    // Shapes & Primitives
    void DrawTriangle(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                      const TEColor &color = TEColor::White());
    void DrawTexturedQuadCorners(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                 const TEVector4 &c0, const TEVector4 &c1, const TEVector4 &c2, const TEVector4 &c3,
                                 const TEVector2 &uv0, const TEVector2 &uv1, const TEVector2 &uv2, const TEVector2 &uv3,
                                 const TERef<Texture> &texture = nullptr, int entityID = -1);
    void DrawCircle(const TEVector2 &center, float radius, const TEColor &color = TEColor::White());
    void DrawLine(const TEVector2 &p1, const TEVector2 &p2, float thickness, const TEColor &color);
    void DrawLight(const RenderLightData &light);
    void SubmitRenderWorld(const RenderFrameData &frame);
    void DrawShadow(const TEVector2 &lightPos, float lightRadius, const TEArray<TEVector2> &vertices);
    void SetAmbientLight(const TEColor &color, float intensity);
    void SetAmbientGradient(const TEColor &sky, const TEColor &horizon, const TEColor &ground, float intensity = 1.0f,
                            float horizonHeight = 0.5f, float horizonSpread = 0.2f);

    // Debug Outlines
    void DrawRectOutline(const TEVector2 &position, const TEVector2 &size, float thickness, const TEColor &color);
    void DrawCircleOutline(const TEVector2 &center, float radius, float thickness, const TEColor &color);

    // Instancing configuration & APIs (2D today, custom-mesh extensible to future 3D)
    void SetInstanceMode(InstanceMode mode);
    InstanceMode GetInstanceMode() const;
    void SetGPUInstanceThreshold(uint32_t threshold);
    uint32_t GetGPUInstanceThreshold() const;

    void DrawQuadInstanced(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                           const TEColor &tintColor = TEColor::White(), float tilingFactor = 1.0f, int entityID = -1);
    void DrawInstancedQuads(const TEArray<QuadInstanceData2D> &instances, const TERef<Texture> &texture = nullptr);
    void DrawInstancedCircles(const TEArray<CircleInstanceData2D> &instances);
    void DrawInstancedMesh(const TERef<VertexArray> &vao, uint32_t indexCount, const TERef<Material> &material,
                           uint32_t instanceCount, int blendMode = 0, const TEColor &color = TEColor::White());

    // Stats
    void ResetStats();
    Statistics GetStats() const;
    bool GetVisibleWorldBounds(TEVector2 &outMin, TEVector2 &outMax) const;

private:
    RenderBatcher m_Batcher;
    TEMatrix4 m_ViewProjection = TEMatrix4(1.0f);
    bool m_HasViewProjection = false;

    TERef<VertexArray> m_UnitQuadVAO;
    TERef<Material> m_Light2DMaterial;
    TEArray<TERef<Material>> m_LightMaterialPool;
    uint32_t m_LightMaterialCursor = 0;

    TEColor m_AmbientSky = TEColor(0.04f, 0.04f, 0.06f, 1.0f);
    TEColor m_AmbientHorizon = TEColor(0.08f, 0.08f, 0.12f, 1.0f);
    TEColor m_AmbientGround = TEColor(0.02f, 0.02f, 0.02f, 1.0f);
    float m_AmbientIntensity = 0.0f;
    float m_AmbientHorizonHeight = 0.5f;
    float m_AmbientHorizonSpread = 0.2f;
    TERef<Material> m_AmbientMaterial;
};

#include "PreRequisites.h"
#include "Renderer2D.hpp"
#include "IndexBuffer.hpp"
#include "Material.hpp"
#include "ShaderLibrary.hpp"
#include "VertexArray.hpp"
#include "VertexBuffer.hpp"
#include "MathEngine.hpp"
#include "MathUtils.hpp"

Renderer2D::Renderer2D()
{
    m_Light2DMaterial = CreateRef<Material>(ShaderLibrary::CreateLight2DShader());

    // Initialize Unit Quad VAO with full 2D vertex layout (Position, Color, TexCoord)
    float quadVertices[] = {-0.5f, -0.5f, 0.0f, 1.0f,  1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, -0.5f, 0.0f,
                            1.0f,  1.0f,  1.0f, 1.0f,  1.0f, 0.0f, 0.5f, 0.5f, 0.0f, 1.0f, 1.0f,  1.0f,
                            1.0f,  1.0f,  1.0f, -0.5f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f,  1.0f};
    uint32_t quadIndices[] = {0, 1, 2, 2, 3, 0};

    m_UnitQuadVAO = VertexArray::Create();
    auto vbo = VertexBuffer::Create(quadVertices, sizeof(quadVertices));
    vbo->SetLayout({{ShaderDataType::Float3, "a_Position"},
                    {ShaderDataType::Float4, "a_Color"},
                    {ShaderDataType::Float2, "a_TexCoord"}});
    auto ibo = IndexBuffer::Create(quadIndices, 6);
    m_UnitQuadVAO->Bind();
    vbo->Bind();
    m_UnitQuadVAO->AddVertexBuffer(vbo);
    m_UnitQuadVAO->SetIndexBuffer(ibo);
}
Renderer2D::~Renderer2D() {}

void Renderer2D::BeginFrame(const TEMatrix4 &viewProjection)
{
    m_ViewProjection = viewProjection;
    m_HasViewProjection = true;
    m_LightMaterialCursor = 0;
    m_Batcher.SetViewProjection(viewProjection);
    m_Batcher.Begin();
}

bool Renderer2D::GetVisibleWorldBounds(TEVector2 &outMin, TEVector2 &outMax) const
{
    if (!m_HasViewProjection)
        return false;

    const float w0 = m_ViewProjection[0].w;
    const float w1 = m_ViewProjection[1].w;
    const float w3 = m_ViewProjection[3].w;
    if (Abs(w0) > 1e-5f || Abs(w1) > 1e-5f || Abs(w3 - 1.0f) > 1e-3f)
        return false;

    const float a = m_ViewProjection[0].x;
    const float b = m_ViewProjection[1].x;
    const float c = m_ViewProjection[0].y;
    const float d = m_ViewProjection[1].y;
    const float tx = m_ViewProjection[3].x;
    const float ty = m_ViewProjection[3].y;

    const float det = a * d - b * c;
    if (Abs(det) < 1e-8f)
        return false;

    const float invDet = 1.0f / det;
    const TEVector2 ndcCorners[4] = {
        TEVector2(-1.0f, -1.0f),
        TEVector2(1.0f, -1.0f),
        TEVector2(1.0f, 1.0f),
        TEVector2(-1.0f, 1.0f),
    };

    bool initialized = false;
    for (int i = 0; i < 4; ++i)
    {
        const float rx = ndcCorners[i].x - tx;
        const float ry = ndcCorners[i].y - ty;
        const float wx = (rx * d - b * ry) * invDet;
        const float wy = (a * ry - rx * c) * invDet;
        if (!initialized)
        {
            outMin = TEVector2(wx, wy);
            outMax = TEVector2(wx, wy);
            initialized = true;
        }
        else
        {
            if (wx < outMin.x)
                outMin.x = wx;
            if (wy < outMin.y)
                outMin.y = wy;
            if (wx > outMax.x)
                outMax.x = wx;
            if (wy > outMax.y)
                outMax.y = wy;
        }
    }
    return initialized;
}

void Renderer2D::Submit(const TERef<VertexArray> &vao, const TERef<Material> &material, const TEMatrix4 &transform,
                        uint32_t indexCount)
{
    m_Batcher.Submit(vao, material, transform, indexCount);
}

void Renderer2D::EndFrame()
{
    // Draw Ambient Light (Fullscreen additive quad)
    if (m_AmbientIntensity > 0.0f)
    {
        if (!m_AmbientMaterial)
        {
            auto shader = ShaderLibrary::CreateAmbientGradientShader();
            if (shader)
                m_AmbientMaterial = CreateRef<Material>(shader);
        }

        if (m_AmbientMaterial && m_AmbientMaterial->GetShader())
        {
            m_AmbientMaterial->SetUniform("u_SkyColor", TEVector4(m_AmbientSky.GetR(), m_AmbientSky.GetG(),
                                                                  m_AmbientSky.GetB(), m_AmbientSky.GetA()));
            m_AmbientMaterial->SetUniform("u_HorizonColor",
                                          TEVector4(m_AmbientHorizon.GetR(), m_AmbientHorizon.GetG(),
                                                    m_AmbientHorizon.GetB(), m_AmbientHorizon.GetA()));
            m_AmbientMaterial->SetUniform("u_GroundColor", TEVector4(m_AmbientGround.GetR(), m_AmbientGround.GetG(),
                                                                     m_AmbientGround.GetB(), m_AmbientGround.GetA()));
            m_AmbientMaterial->SetUniform("u_Intensity", m_AmbientIntensity);
            m_AmbientMaterial->SetUniform("u_HorizonHeight", m_AmbientHorizonHeight);
            m_AmbientMaterial->SetUniform("u_HorizonSpread", m_AmbientHorizonSpread);

            // Draw very large quad to cover entire view (Additive Ambient Light so it never occludes sprites)
            m_Batcher.Submit(m_UnitQuadVAO, m_AmbientMaterial,
                             TEMatrix4::Scale(TEMatrix4(1.0f), TEVector(1000000.0f, 1000000.0f, 1.0f)), 6,
                             1 /* Additive */, m_AmbientSky);
        }
    }

    m_Batcher.End();
    m_Batcher.Flush();
}

void Renderer2D::Flush() { m_Batcher.Flush(); }

void Renderer2D::DrawTriangle(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEColor &color)
{
    m_Batcher.DrawTriangle(p1, p2, p3, color.ToVector4());
}

void Renderer2D::DrawTexturedQuadCorners(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2,
                                         const TEVector2 &p3, const TEVector4 &c0, const TEVector4 &c1,
                                         const TEVector4 &c2, const TEVector4 &c3, const TEVector2 &uv0,
                                         const TEVector2 &uv1, const TEVector2 &uv2, const TEVector2 &uv3,
                                         const TERef<Texture> &texture, int entityID)
{
    m_Batcher.DrawTexturedQuadCorners(p0, p1, p2, p3, c0, c1, c2, c3, uv0, uv1, uv2, uv3, texture, entityID);
}

void Renderer2D::DrawCircle(const TEVector2 &center, float radius, const TEColor &color)
{
    CircleInstanceData2D inst;
    inst.Position = TEVector(center.x, center.y, 0.0f);
    inst.Radius = radius;
    inst.Color = color.ToVector4();
    inst.EntityID = -1;
    m_Batcher.DrawCircleInstanced(inst);
}

void Renderer2D::DrawLight(const RenderLightData &light)
{
    if (light.Radius <= 0.001f || light.Intensity <= 0.0f)
        return;

    if (!m_Light2DMaterial)
    {
        auto shader = ShaderLibrary::CreateLight2DShader();
        if (shader)
            m_Light2DMaterial = CreateRef<Material>(shader);
    }

    if (!m_Light2DMaterial || !m_UnitQuadVAO)
        return;

    TERef<Material> lightMat;
    if (m_LightMaterialCursor < m_LightMaterialPool.Num())
    {
        lightMat = m_LightMaterialPool[m_LightMaterialCursor++];
    }
    else
    {
        lightMat = CreateRef<Material>(m_Light2DMaterial->GetShader());
        m_LightMaterialPool.Add(lightMat);
        ++m_LightMaterialCursor;
    }

    TEVector4 colVec(light.Color.r, light.Color.g, light.Color.b, light.Color.a);
    lightMat->SetUniform("u_Color", colVec);
    lightMat->SetUniform("u_Intensity", light.Intensity);
    lightMat->SetUniform("u_LightType", static_cast<int>(light.Type));
    lightMat->SetUniform("u_Radius", light.Radius);
    lightMat->SetUniform("u_FalloffExponent", light.FalloffExponent > 0.0f ? light.FalloffExponent : 2.0f);
    lightMat->SetUniform("u_InnerAngle", light.InnerAngle);
    lightMat->SetUniform("u_OuterAngle", light.OuterAngle);
    lightMat->SetUniform("u_Direction", TEVector2(light.Direction.x, light.Direction.y));

    const TEVector2 position(light.Position.x, light.Position.y);
    const float rotationRadians = light.RotationRadians;

    float lineLength = 0.0f;
    TEMatrix4 transform(1.0f);

    if (light.Type == ERenderLightType::Point)
    {
        float diameter = light.Radius * 2.0f;
        TEMatrix4 translation =
            MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(position.x, position.y, 0.0f));
        TEMatrix4 scale = MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(diameter, diameter, 1.0f));
        transform = translation * scale;
    }
    else if (light.Type == ERenderLightType::Spot)
    {
        float diameter = light.Radius * 2.0f;
        TEMatrix4 translation =
            MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(position.x, position.y, 0.0f));
        TEMatrix4 rotation =
            MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), rotationRadians, TEVector(0.0f, 0.0f, 1.0f));
        TEMatrix4 scale = MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(diameter, diameter, 1.0f));
        transform = translation * rotation * scale;
    }
    else if (light.Type == ERenderLightType::Line)
    {
        lineLength = Sqrt(light.LineOffset.x * light.LineOffset.x + light.LineOffset.y * light.LineOffset.y);
        lightMat->SetUniform("u_LineLength", lineLength);

        float baseAngle = Atan2(light.LineOffset.y, light.LineOffset.x);
        float totalAngle = baseAngle + rotationRadians;
        float cosR = Cos(rotationRadians);
        float sinR = Sin(rotationRadians);
        TEVector2 rotatedOffset = {light.LineOffset.x * cosR - light.LineOffset.y * sinR,
                                   light.LineOffset.x * sinR + light.LineOffset.y * cosR};

        float quadW = lineLength + light.Radius * 2.0f;
        float quadH = light.Radius * 2.0f;

        TEMatrix4 translation = MathEngine::Get().GetActiveAPI()->Translate(
            TEMatrix4(1.0f), TEVector(position.x + rotatedOffset.x * 0.5f, position.y + rotatedOffset.y * 0.5f, 0.0f));
        TEMatrix4 rotation =
            MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), totalAngle, TEVector(0.0f, 0.0f, 1.0f));
        TEMatrix4 scale = MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(quadW, quadH, 1.0f));
        transform = translation * rotation * scale;
    }

    m_Batcher.Submit(m_UnitQuadVAO, lightMat, transform, 6, 1 /* Additive */, light.Color);
}

void Renderer2D::SubmitRenderWorld(const RenderFrameData &frame)
{
    const bool applyLighting = (frame.ShadingMode == EShadingMode::Lit);
    if (applyLighting && frame.HasAmbient)
    {
        SetAmbientGradient(frame.Ambient.SkyColor, frame.Ambient.HorizonColor, frame.Ambient.GroundColor,
                           frame.Ambient.Intensity, frame.Ambient.HorizonHeight, frame.Ambient.HorizonSpread);
    }
    else
    {
        m_AmbientIntensity = 0.0f;
    }

    for (size_t i = 0; i < frame.Packets.Num(); ++i)
    {
        const RenderPacket &pkt = frame.Packets[i];
        // RenderWorld sorts 2D packets back-to-front by world Z; flatten Z to 0 before submitting
        // so foreground 2D layers (z > 0) are never clipped against the DX11 [0, 1] NDC near plane.
        TEMatrix4 drawTransform = pkt.WorldTransform;
        drawTransform.m[3][2] = 0.0f;
        switch (pkt.Kind)
        {
        case ERenderPacketKind::SpriteQuad:
            if (pkt.MaterialRef && pkt.MaterialRef->GetShader() && m_UnitQuadVAO)
            {
                int32 blend = pkt.MaterialRef->GetRenderState().BlendMode == EMaterialBlendMode::Additive ? 1 : 0;
                m_Batcher.Submit(m_UnitQuadVAO, pkt.MaterialRef, drawTransform, 6, blend, pkt.Color);
            }
            else
            {
                TEColor finalColor = pkt.Color;
                if (pkt.MaterialRef)
                {
                    auto mc = pkt.MaterialRef->GetColor().GetValue();
                    auto pc = pkt.Color.GetValue();
                    finalColor = TEColor(pc.r * mc.r, pc.g * mc.g, pc.b * mc.b, pc.a * mc.a);
                }
                if (pkt.TextureRef)
                    DrawQuad(drawTransform, pkt.TextureRef, 1.0f, finalColor, static_cast<int>(pkt.SourceEntity));
                else
                    DrawQuad(drawTransform, finalColor, static_cast<int>(pkt.SourceEntity));
            }
            break;
        case ERenderPacketKind::SubRectQuad:
            if (pkt.TextureRef)
                m_Batcher.DrawQuadSubRect(drawTransform, pkt.TextureRef, pkt.Params0, pkt.Color.ToVector4(),
                                          static_cast<int>(pkt.SourceEntity));
            else
                DrawQuad(drawTransform, pkt.Color, static_cast<int>(pkt.SourceEntity));
            break;
        case ERenderPacketKind::BoxShape:
            DrawQuad(drawTransform, pkt.Color, static_cast<int>(pkt.SourceEntity));
            break;
        case ERenderPacketKind::CircleShape:
        {
            const TEVector2 pos(pkt.WorldTransform.m[3][0], pkt.WorldTransform.m[3][1]);
            if (pkt.Params1.z > 0.5f)
                DrawCircleOutline(pos, pkt.Params1.x, pkt.Params1.y, pkt.Color);
            else
                DrawCircle(pos, pkt.Params1.x, pkt.Color);
            break;
        }
        case ERenderPacketKind::TriangleShape:
            DrawTriangle(TEVector2(pkt.Params0.x, pkt.Params0.y), TEVector2(pkt.Params0.z, pkt.Params0.w),
                         TEVector2(pkt.Params1.x, pkt.Params1.y), pkt.Color);
            break;
        case ERenderPacketKind::LineSegment:
            DrawLine(TEVector2(pkt.Params0.x, pkt.Params0.y), TEVector2(pkt.Params0.z, pkt.Params0.w), pkt.Params1.x,
                     pkt.Color);
            break;
        default:
            break;
        }
    }

    if (applyLighting)
    {
        for (size_t i = 0; i < frame.Lights.Num(); ++i)
        {
            DrawLight(frame.Lights[i]);
        }
    }

    for (size_t i = 0; i < frame.CustomCallbacks.Num(); ++i)
    {
        if (frame.CustomCallbacks[i])
            frame.CustomCallbacks[i](this);
    }
}

void Renderer2D::DrawShadow(const TEVector2 &lightPos, float lightRadius, const TEArray<TEVector2> &vertices)
{
    if (vertices.Num() < 2)
        return;

    // Find the two silhouette vertices: the ones that form the widest angle from the light.
    TEVector2 lp(lightPos.x, lightPos.y);

    // Compute angles from light to each vertex
    TEArray<float> angles;
    for (const auto &v : vertices)
    {
        TEVector2 dir = TEVector2(v.x, v.y) - lp;
        angles.Add(Atan2(dir.y, dir.x));
    }

    // Find the two vertices that form the widest angular spread from the light.
    int bestA = 0, bestB = 1;
    float maxSpread = -1.0f;
    for (size_t i = 0; i < vertices.Num(); i++)
    {
        for (size_t j = i + 1; j < vertices.Num(); j++)
        {
            float diff = angles[j] - angles[i];
            while (diff > 3.14159265f)
                diff -= 2.0f * 3.14159265f;
            while (diff < -3.14159265f)
                diff += 2.0f * 3.14159265f;
            float absDiff = Abs(diff);

            if (absDiff > maxSpread)
            {
                maxSpread = absDiff;
                bestA = (int)i;
                bestB = (int)j;
            }
        }
    }

    // Project ray from light through each silhouette vertex
    float projDist = lightRadius * 3.0f;

    TEVector2 cA(vertices[bestA].x, vertices[bestA].y);
    TEVector2 cB(vertices[bestB].x, vertices[bestB].y);

    TEVector2 dirA = cA - lp;
    float lenA = dirA.Length();
    if (lenA > 0.0001f)
        dirA = dirA * (1.0f / lenA);

    TEVector2 dirB = cB - lp;
    float lenB = dirB.Length();
    if (lenB > 0.0001f)
        dirB = dirB * (1.0f / lenB);

    TEVector2 farA = cA + dirA * projDist;
    TEVector2 farB = cB + dirB * projDist;

    DrawTriangle(TEVector2(cA.x, cA.y), TEVector2(cB.x, cB.y), TEVector2(farB.x, farB.y),
                 TEColor(0.0f, 0.0f, 0.0f, 1.0f));
    DrawTriangle(TEVector2(cA.x, cA.y), TEVector2(farB.x, farB.y), TEVector2(farA.x, farA.y),
                 TEColor(0.0f, 0.0f, 0.0f, 1.0f));
}

void Renderer2D::SetAmbientLight(const TEColor &color, float intensity)
{
    m_AmbientSky = color;
    m_AmbientHorizon = color;
    m_AmbientGround = color;
    m_AmbientIntensity = intensity;
}

void Renderer2D::SetAmbientGradient(const TEColor &sky, const TEColor &horizon, const TEColor &ground, float intensity,
                                    float horizonHeight, float horizonSpread)
{
    m_AmbientSky = sky;
    m_AmbientHorizon = horizon;
    m_AmbientGround = ground;
    m_AmbientIntensity = intensity;
    m_AmbientHorizonHeight = horizonHeight;
    m_AmbientHorizonSpread = horizonSpread;
}

void Renderer2D::DrawRectOutline(const TEVector2 &position, const TEVector2 &size, float thickness,
                                 const TEColor &color)
{
    // position is center, size is total width/height
    // Top
    DrawQuad({position.x, position.y + size.y * 0.5f}, {size.x, thickness}, color);
    // Bottom
    DrawQuad({position.x, position.y - size.y * 0.5f}, {size.x, thickness}, color);
    // Left
    DrawQuad({position.x - size.x * 0.5f, position.y}, {thickness, size.y}, color);
    // Right
    DrawQuad({position.x + size.x * 0.5f, position.y}, {thickness, size.y}, color);
}

void Renderer2D::DrawLine(const TEVector2 &p1, const TEVector2 &p2, float thickness, const TEColor &color)
{
    TEVector2 dir = p2 - p1;
    float length = dir.Length();
    if (length < 0.0001f)
        return;

    float angle = atan2(dir.y, dir.x);
    TEVector2 mid = (p1 + p2) * 0.5f;

    TEMatrix4 translation = MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(mid.x, mid.y, 0.0f));
    TEMatrix4 rotation = MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), angle, TEVector(0.0f, 0.0f, 1.0f));
    TEMatrix4 scale = MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(length, thickness, 1.0f));
    TEMatrix4 transform = translation * rotation * scale;

    DrawQuad(transform, color);
}

void Renderer2D::DrawCircleOutline(const TEVector2 &center, float radius, float thickness, const TEColor &color)
{
    const int segments = 40; // Reduced from 64 for better performance while keeping it smooth
    for (int i = 0; i < segments; i++)
    {
        float a1 = 2.0f * 3.14159f * (float)i / segments;
        float a2 = 2.0f * 3.14159f * (float)(i + 1) / segments;

        TEVector2 p1 = center + TEVector2(cos(a1) * radius, sin(a1) * radius);
        TEVector2 p2 = center + TEVector2(cos(a2) * radius, sin(a2) * radius);

        DrawLine(p1, p2, thickness, color);
    }
}

void Renderer2D::DrawQuad(const TEVector2 &position, const TEVector2 &size, const TEColor &color)
{
    DrawQuad(TEVector(position.x, position.y, 0.0f), size, color);
}

void Renderer2D::DrawQuad(const TEVector &position, const TEVector2 &size, const TEColor &color)
{
    TEMatrix4 transform = MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), position) *
                          MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    DrawQuad(transform, color);
}

void Renderer2D::DrawQuad(const TEVector2 &position, const TEVector2 &size, const TERef<Texture> &texture,
                          float tilingFactor, const TEColor &tintColor)
{
    DrawQuad(TEVector(position.x, position.y, 0.0f), size, texture, tilingFactor, tintColor);
}

void Renderer2D::DrawQuad(const TEVector &position, const TEVector2 &size, const TERef<Texture> &texture,
                          float tilingFactor, const TEColor &tintColor)
{
    TEMatrix4 transform = MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), position) *
                          MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    DrawQuad(transform, texture, tilingFactor, tintColor);
}

void Renderer2D::DrawQuad(const TEMatrix4 &transform, const TEColor &color, int entityID)
{
    m_Batcher.DrawQuad(transform, color.ToVector4(), entityID);
}

void Renderer2D::DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor,
                          const TEColor &tintColor, int entityID)
{
    m_Batcher.DrawQuad(transform, texture, tilingFactor, tintColor.ToVector4(), entityID);
}

void Renderer2D::DrawRotatedQuad(const TEVector2 &position, const TEVector2 &size, float rotation, const TEColor &color)
{
    DrawRotatedQuad(TEVector(position.x, position.y, 0.0f), size, rotation, color);
}

void Renderer2D::DrawRotatedQuad(const TEVector &position, const TEVector2 &size, float rotation, const TEColor &color)
{
    TEMatrix4 transform =
        MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), position) *
        MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), rotation, TEVector(0.0f, 0.0f, 1.0f)) *
        MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    DrawQuad(transform, color);
}

void Renderer2D::DrawRotatedQuad(const TEVector2 &position, const TEVector2 &size, float rotation,
                                 const TERef<Texture> &texture, float tilingFactor, const TEColor &tintColor)
{
    DrawRotatedQuad(TEVector(position.x, position.y, 0.0f), size, rotation, texture, tilingFactor, tintColor);
}

void Renderer2D::DrawRotatedQuad(const TEVector &position, const TEVector2 &size, float rotation,
                                 const TERef<Texture> &texture, float tilingFactor, const TEColor &tintColor)
{
    TEMatrix4 transform =
        MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), position) *
        MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), rotation, TEVector(0.0f, 0.0f, 1.0f)) *
        MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    DrawQuad(transform, texture, tilingFactor, tintColor);
}

void Renderer2D::DrawQuadSubRect(const TEVector2 &position, const TEVector2 &size, const TERef<Texture> &texture,
                                 const TEVector4 &uvRect, const TEColor &tintColor, int entityID)
{
    TEMatrix4 transform =
        MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(position.x, position.y, 0.0f)) *
        MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    m_Batcher.DrawQuadSubRect(transform, texture, uvRect, tintColor.ToVector4(), entityID);
}

void Renderer2D::DrawRotatedQuadSubRect(const TEVector2 &position, const TEVector2 &size, float rotation,
                                        const TERef<Texture> &texture, const TEVector4 &uvRect,
                                        const TEColor &tintColor, int entityID)
{
    TEMatrix4 transform =
        MathEngine::Get().GetActiveAPI()->Translate(TEMatrix4(1.0f), TEVector(position.x, position.y, 0.0f)) *
        MathEngine::Get().GetActiveAPI()->Rotate(TEMatrix4(1.0f), rotation, TEVector(0.0f, 0.0f, 1.0f)) *
        MathEngine::Get().GetActiveAPI()->Scale(TEMatrix4(1.0f), TEVector(size.x, size.y, 1.0f));
    m_Batcher.DrawQuadSubRect(transform, texture, uvRect, tintColor.ToVector4(), entityID);
}

void Renderer2D::SetInstanceMode(InstanceMode mode) { m_Batcher.SetInstanceMode(mode); }
InstanceMode Renderer2D::GetInstanceMode() const { return m_Batcher.GetInstanceMode(); }
void Renderer2D::SetGPUInstanceThreshold(uint32_t threshold) { m_Batcher.SetGPUInstanceThreshold(threshold); }
uint32_t Renderer2D::GetGPUInstanceThreshold() const { return m_Batcher.GetGPUInstanceThreshold(); }

void Renderer2D::DrawQuadInstanced(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                                   const TEColor &tintColor, float tilingFactor, int entityID)
{
    QuadInstanceData2D inst;
    inst.SetTransform(InstanceTransform2D::FromMatrix(transform));
    inst.Color = tintColor.ToVector4();
    inst.UVRect = uvRect;
    inst.TilingFactor = tilingFactor;
    inst.EntityID = entityID;
    m_Batcher.DrawQuadInstanced(inst, texture);
}

void Renderer2D::DrawInstancedQuads(const TEArray<QuadInstanceData2D> &instances, const TERef<Texture> &texture)
{
    m_Batcher.DrawInstancedQuads(instances.GetData(), TECast<uint32_t>(instances.Num()), texture);
}

void Renderer2D::DrawInstancedCircles(const TEArray<CircleInstanceData2D> &instances)
{
    m_Batcher.DrawInstancedCircles(instances.GetData(), TECast<uint32_t>(instances.Num()));
}

void Renderer2D::DrawInstancedMesh(const TERef<VertexArray> &vao, uint32_t indexCount, const TERef<Material> &material,
                                   uint32_t instanceCount, int blendMode, const TEColor &color)
{
    m_Batcher.SubmitInstanced(vao, indexCount, material, instanceCount, blendMode, color);
}

void Renderer2D::ResetStats() { m_Batcher.ResetStats(); }

Renderer2D::Statistics Renderer2D::GetStats() const
{
    auto bStats = m_Batcher.GetStats();
    Statistics stats;
    stats.DrawCalls = bStats.DrawCalls;
    stats.QuadCount = bStats.QuadCount;
    stats.CPUQuadCount = bStats.CPUQuadCount;
    stats.GPUInstanceCount = bStats.GPUInstanceCount;
    stats.InstancedDrawCalls = bStats.InstancedDrawCalls;
    stats.CircleCount = bStats.CircleCount;
    stats.TriangleCount = bStats.TriangleCount;
    return stats;
}

TERef<Renderer2D> Renderer2D::Create() { return CreateRef<Renderer2D>(); }

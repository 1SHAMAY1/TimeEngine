#include "PreRequisites.h"
#include "RenderBatcher.hpp"
#include "Renderer2D.hpp"
#include "Time/Instrumentor.hpp"
#include "RenderCommand.hpp"
#include "ShaderLibrary.hpp"

RenderBatcher::RenderBatcher() { Init(); }

RenderBatcher::~RenderBatcher() { Shutdown(); }

void RenderBatcher::Init()
{
    m_QuadVertexBuffer.Resize(MaxVertices);
    m_QuadVertexBufferBase = m_QuadVertexBuffer.GetData();
    m_QuadVertexBufferPtr = m_QuadVertexBufferBase;

    m_QuadVA = VertexArray::Create();
    m_QuadVB = VertexBuffer::Create((uint32_t)(MaxVertices * sizeof(QuadVertex)));

    if (m_QuadVB)
    {
        m_QuadVB->SetLayout({{ShaderDataType::Float3, "a_Position"},
                             {ShaderDataType::Float4, "a_Color"},
                             {ShaderDataType::Float2, "a_TexCoord"},
                             {ShaderDataType::Float, "a_TexIndex"},
                             {ShaderDataType::Float, "a_TilingFactor"},
                             {ShaderDataType::Int, "a_EntityID"}});
    }

    TEArray<uint32_t> quadIndices;
    quadIndices.Resize(MaxIndices);
    uint32_t offset = 0;
    for (uint32_t i = 0; i < MaxIndices; i += 6)
    {
        quadIndices[i + 0] = offset + 0;
        quadIndices[i + 1] = offset + 1;
        quadIndices[i + 2] = offset + 2;
        quadIndices[i + 3] = offset + 2;
        quadIndices[i + 4] = offset + 3;
        quadIndices[i + 5] = offset + 0;
        offset += 4;
    }

    TERef<IndexBuffer> quadIB = IndexBuffer::Create(quadIndices.GetData(), (uint32_t)MaxIndices);
    if (m_QuadVA)
    {
        if (m_QuadVB)
            m_QuadVA->AddVertexBuffer(m_QuadVB);
        if (quadIB)
            m_QuadVA->SetIndexBuffer(quadIB);
    }

    // Shared static unit quad geometry (slot 0) for GPU instanced quads & SDF circles
    float unitQuadVertices[] = {
        -0.5f, -0.5f, 0.0f, 0.0f, 0.0f,
         0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
         0.5f,  0.5f, 0.0f, 1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
    };
    uint32_t unitQuadIndices[] = {0, 1, 2, 2, 3, 0};

    m_UnitQuadVB = VertexBuffer::Create(unitQuadVertices, sizeof(unitQuadVertices));
    if (m_UnitQuadVB)
    {
        m_UnitQuadVB->SetLayout({{ShaderDataType::Float3, "a_Position"},
                                 {ShaderDataType::Float2, "a_TexCoord"}});
    }
    TERef<IndexBuffer> unitQuadIB = IndexBuffer::Create(unitQuadIndices, 6);

    // GPU instanced quad VAO (slot 0 = unit quad, slot 1 = QuadInstanceData2D)
    m_InstancedQuadVA = VertexArray::Create();
    m_QuadInstanceVB = VertexBuffer::Create(TECast<uint32_t>(MaxInstances * sizeof(QuadInstanceData2D)));
    if (m_QuadInstanceVB)
    {
        m_QuadInstanceVB->SetLayout({{ShaderDataType::Float3, "i_Position", false, 1},
                                     {ShaderDataType::Float, "i_Rotation", false, 1},
                                     {ShaderDataType::Float2, "i_Scale", false, 1},
                                     {ShaderDataType::Float4, "i_Color", false, 1},
                                     {ShaderDataType::Float4, "i_UVRect", false, 1},
                                     {ShaderDataType::Float, "i_TexIndex", false, 1},
                                     {ShaderDataType::Float, "i_TilingFactor", false, 1},
                                     {ShaderDataType::Int, "i_EntityID", false, 1},
                                     {ShaderDataType::Float, "i_Pad", false, 1}});
    }
    if (m_InstancedQuadVA && m_UnitQuadVB && m_QuadInstanceVB && unitQuadIB)
    {
        m_InstancedQuadVA->AddVertexBuffer(m_UnitQuadVB);
        m_InstancedQuadVA->AddVertexBuffer(m_QuadInstanceVB);
        m_InstancedQuadVA->SetIndexBuffer(unitQuadIB);
    }
    m_QuadInstances.Reserve(1024);

    // GPU instanced SDF circle VAO (slot 0 = unit quad, slot 1 = CircleInstanceData2D)
    m_InstancedCircleVA = VertexArray::Create();
    m_CircleInstanceVB = VertexBuffer::Create(TECast<uint32_t>(MaxInstances * sizeof(CircleInstanceData2D)));
    if (m_CircleInstanceVB)
    {
        m_CircleInstanceVB->SetLayout({{ShaderDataType::Float3, "i_Position", false, 1},
                                       {ShaderDataType::Float, "i_Radius", false, 1},
                                       {ShaderDataType::Float4, "i_Color", false, 1},
                                       {ShaderDataType::Int, "i_EntityID", false, 1}});
    }
    if (m_InstancedCircleVA && m_UnitQuadVB && m_CircleInstanceVB && unitQuadIB)
    {
        m_InstancedCircleVA->AddVertexBuffer(m_UnitQuadVB);
        m_InstancedCircleVA->AddVertexBuffer(m_CircleInstanceVB);
        m_InstancedCircleVA->SetIndexBuffer(unitQuadIB);
    }
    m_CircleInstances.Reserve(1024);

    // Dynamic CPU triangle batch (avoids per-triangle VAO/VBO/IBO allocation)
    m_TriangleVA = VertexArray::Create();
    m_TriangleVB = VertexBuffer::Create(TECast<uint32_t>(MaxTriangles * 3 * sizeof(TriangleVertex)));
    if (m_TriangleVB)
    {
        m_TriangleVB->SetLayout({{ShaderDataType::Float3, "a_Position"},
                                 {ShaderDataType::Float4, "a_Color"}});
    }
    TEArray<uint32_t> triIndices;
    triIndices.Resize(MaxTriangles * 3);
    for (uint32_t i = 0; i < TECast<uint32_t>(MaxTriangles * 3); ++i)
        triIndices[i] = i;
    TERef<IndexBuffer> triIB = IndexBuffer::Create(triIndices.GetData(), TECast<uint32_t>(MaxTriangles * 3));
    if (m_TriangleVA && m_TriangleVB && triIB)
    {
        m_TriangleVA->AddVertexBuffer(m_TriangleVB);
        m_TriangleVA->SetIndexBuffer(triIB);
    }
    m_TriangleVertices.Reserve(512);

    m_TextureSlots.Resize(MaxTextureSlots);
    uint32_t whiteData = 0xffffffff;
    m_WhiteTexture = Texture::Create(1, 1, &whiteData);
    if (m_WhiteTexture)
    {
        m_TextureSlots[0] = m_WhiteTexture;
    }

    m_QuadVertexPositions[0] = {-0.5f, -0.5f, 0.0f, 1.0f};
    m_QuadVertexPositions[1] = {0.5f, -0.5f, 0.0f, 1.0f};
    m_QuadVertexPositions[2] = {0.5f, 0.5f, 0.0f, 1.0f};
    m_QuadVertexPositions[3] = {-0.5f, 0.5f, 0.0f, 1.0f};
}

void RenderBatcher::Shutdown()
{
    m_QuadVertexBufferBase = nullptr;
    m_QuadVertexBufferPtr = nullptr;
}

void RenderBatcher::Begin()
{
    ResetStats();
    StartBatch();
    m_DrawCommands.Empty();
}

void RenderBatcher::End()
{
    // Batch accumulation end
}

void RenderBatcher::StartBatch()
{
    m_QuadIndexCount = 0;
    m_QuadVertexBufferPtr = m_QuadVertexBufferBase;
    m_TextureSlotIndex = 1;
    m_QuadInstances.Empty();
    m_CircleInstances.Empty();
    m_TriangleVertices.Empty();
}

void RenderBatcher::NextBatch()
{
    Flush();
    StartBatch();
}

float RenderBatcher::ResolveTextureSlot(const TERef<Texture> &texture)
{
    if (!texture)
        return 0.0f;

    for (uint32_t i = 1; i < m_TextureSlotIndex; i++)
    {
        if (m_TextureSlots[i] == texture)
            return static_cast<float>(i);
    }

    if (m_TextureSlotIndex >= MaxTextureSlots)
        NextBatch();

    const float slot = static_cast<float>(m_TextureSlotIndex);
    m_TextureSlots[m_TextureSlotIndex] = texture;
    m_TextureSlotIndex++;
    return slot;
}

void RenderBatcher::Submit(const TERef<VertexArray> &vao, const TERef<Material> &material, const TEMatrix4 &transform,
                           uint32_t indexCount, int blendMode, const TEColor &color)
{
    m_DrawCommands.Add({vao, material, transform, color, indexCount, 1, blendMode});
}

void RenderBatcher::SubmitInstanced(const TERef<VertexArray> &vao, uint32_t indexCount,
                                    const TERef<Material> &material, uint32_t instanceCount, int blendMode,
                                    const TEColor &color)
{
    if (!vao || indexCount == 0 || instanceCount == 0)
        return;
    m_DrawCommands.Add({vao, material, TEMatrix4(1.0f), color, indexCount, instanceCount, blendMode});
}

void RenderBatcher::DrawQuad(const TEMatrix4 &transform, const TEVector4 &color, int entityID)
{
    if (m_InstanceMode == InstanceMode::GPU)
    {
        QuadInstanceData2D inst;
        inst.SetTransform(InstanceTransform2D::FromMatrix(transform));
        inst.Color = color;
        inst.UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
        inst.TexIndex = 0.0f;
        inst.TilingFactor = 1.0f;
        inst.EntityID = entityID;
        DrawQuadInstanced(inst, nullptr);
        return;
    }

    constexpr size_t quadVertexCount = 4;
    const float textureIndex = 0.0f; // White texture
    constexpr TEVector2 textureCoords[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    const float tilingFactor = 1.0f;

    if (m_QuadIndexCount >= MaxIndices)
        NextBatch();

    for (size_t i = 0; i < quadVertexCount; i++)
    {
        TEVector4 p = transform * m_QuadVertexPositions[i];
        m_QuadVertexBufferPtr->Position = {p.x, p.y, p.z};
        m_QuadVertexBufferPtr->Color = color;
        m_QuadVertexBufferPtr->TexCoord = textureCoords[i];
        m_QuadVertexBufferPtr->TexIndex = textureIndex;
        m_QuadVertexBufferPtr->TilingFactor = tilingFactor;
        m_QuadVertexBufferPtr->EntityID = entityID;
        m_QuadVertexBufferPtr++;
    }

    m_QuadIndexCount += 6;
    m_Stats.QuadCount++;
    m_Stats.CPUQuadCount++;
}

void RenderBatcher::DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor,
                             const TEVector4 &tintColor, int entityID)
{
    if (m_InstanceMode == InstanceMode::GPU)
    {
        QuadInstanceData2D inst;
        inst.SetTransform(InstanceTransform2D::FromMatrix(transform));
        inst.Color = tintColor;
        inst.UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
        inst.TexIndex = 0.0f;
        inst.TilingFactor = tilingFactor;
        inst.EntityID = entityID;
        DrawQuadInstanced(inst, texture);
        return;
    }

    constexpr size_t quadVertexCount = 4;
    constexpr TEVector2 textureCoords[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};

    if (m_QuadIndexCount >= MaxIndices)
        NextBatch();

    const float textureIndex = ResolveTextureSlot(texture);

    for (size_t i = 0; i < quadVertexCount; i++)
    {
        TEVector4 p = transform * m_QuadVertexPositions[i];
        m_QuadVertexBufferPtr->Position = {p.x, p.y, p.z};
        m_QuadVertexBufferPtr->Color = tintColor;
        m_QuadVertexBufferPtr->TexCoord = textureCoords[i];
        m_QuadVertexBufferPtr->TexIndex = textureIndex;
        m_QuadVertexBufferPtr->TilingFactor = tilingFactor;
        m_QuadVertexBufferPtr->EntityID = entityID;
        m_QuadVertexBufferPtr++;
    }

    m_QuadIndexCount += 6;
    m_Stats.QuadCount++;
    m_Stats.CPUQuadCount++;
}

void RenderBatcher::DrawQuadSubRect(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                                    const TEVector4 &tintColor, int entityID)
{
    if (m_InstanceMode == InstanceMode::GPU)
    {
        QuadInstanceData2D inst;
        inst.SetTransform(InstanceTransform2D::FromMatrix(transform));
        inst.Color = tintColor;
        inst.UVRect = uvRect;
        inst.TexIndex = 0.0f;
        inst.TilingFactor = 1.0f;
        inst.EntityID = entityID;
        DrawQuadInstanced(inst, texture);
        return;
    }

    constexpr size_t quadVertexCount = 4;
    const TEVector2 textureCoords[] = {
        {uvRect.x, uvRect.y}, {uvRect.z, uvRect.y}, {uvRect.z, uvRect.w}, {uvRect.x, uvRect.w}};

    if (m_QuadIndexCount >= MaxIndices)
        NextBatch();

    const float textureIndex = ResolveTextureSlot(texture);

    for (size_t i = 0; i < quadVertexCount; i++)
    {
        TEVector4 p = transform * m_QuadVertexPositions[i];
        m_QuadVertexBufferPtr->Position = {p.x, p.y, p.z};
        m_QuadVertexBufferPtr->Color = tintColor;
        m_QuadVertexBufferPtr->TexCoord = textureCoords[i];
        m_QuadVertexBufferPtr->TexIndex = textureIndex;
        m_QuadVertexBufferPtr->TilingFactor = 1.0f;
        m_QuadVertexBufferPtr->EntityID = entityID;
        m_QuadVertexBufferPtr++;
    }

    m_QuadIndexCount += 6;
    m_Stats.QuadCount++;
    m_Stats.CPUQuadCount++;
}

void RenderBatcher::DrawTexturedQuadCorners(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2,
                                            const TEVector2 &p3, const TEVector4 &c0, const TEVector4 &c1,
                                            const TEVector4 &c2, const TEVector4 &c3, const TEVector2 &uv0,
                                            const TEVector2 &uv1, const TEVector2 &uv2, const TEVector2 &uv3,
                                            const TERef<Texture> &texture, int entityID)
{
    if (m_QuadIndexCount + 6 > MaxIndices)
        NextBatch();

    const float textureIndex = ResolveTextureSlot(texture);
    const TEVector2 pts[4] = {p0, p1, p2, p3};
    const TEVector4 cols[4] = {c0, c1, c2, c3};
    const TEVector2 uvs[4] = {uv0, uv1, uv2, uv3};

    for (size_t i = 0; i < 4; ++i)
    {
        m_QuadVertexBufferPtr->Position = {pts[i].x, pts[i].y, 0.0f};
        m_QuadVertexBufferPtr->Color = cols[i];
        m_QuadVertexBufferPtr->TexCoord = uvs[i];
        m_QuadVertexBufferPtr->TexIndex = textureIndex;
        m_QuadVertexBufferPtr->TilingFactor = 1.0f;
        m_QuadVertexBufferPtr->EntityID = entityID;
        m_QuadVertexBufferPtr++;
    }

    m_QuadIndexCount += 6;
    m_Stats.QuadCount++;
    m_Stats.CPUQuadCount++;
}

void RenderBatcher::DrawQuadInstanced(const QuadInstanceData2D &instance, const TERef<Texture> &texture)
{
    if (m_QuadInstances.Num() >= MaxInstances)
        NextBatch();

    QuadInstanceData2D copy = instance;
    copy.TexIndex = texture ? ResolveTextureSlot(texture) : instance.TexIndex;
    m_QuadInstances.Add(copy);
    m_Stats.QuadCount++;
    m_Stats.GPUInstanceCount++;
}

void RenderBatcher::DrawInstancedQuads(const QuadInstanceData2D *instances, uint32_t count,
                                       const TERef<Texture> &texture)
{
    if (!instances || count == 0)
        return;

    const bool useCPU = (m_InstanceMode == InstanceMode::CPU) ||
                        (m_InstanceMode == InstanceMode::Auto && count < m_GPUInstanceThreshold);
    if (useCPU)
    {
        const float texIdx = ResolveTextureSlot(texture);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (m_QuadIndexCount >= MaxIndices)
                NextBatch();

            const auto &inst = instances[i];
            const float c = Cos(inst.Rotation);
            const float s = Sin(inst.Rotation);
            const TEVector2 uvs[4] = {{inst.UVRect.x, inst.UVRect.y},
                                      {inst.UVRect.z, inst.UVRect.y},
                                      {inst.UVRect.z, inst.UVRect.w},
                                      {inst.UVRect.x, inst.UVRect.w}};
            const float resolvedTex = texture ? texIdx : inst.TexIndex;
            for (int v = 0; v < 4; ++v)
            {
                const float sx = m_QuadVertexPositions[v].x * inst.Scale.x;
                const float sy = m_QuadVertexPositions[v].y * inst.Scale.y;
                const float rx = sx * c - sy * s + inst.Position.x;
                const float ry = sx * s + sy * c + inst.Position.y;
                m_QuadVertexBufferPtr->Position = {rx, ry, inst.Position.z};
                m_QuadVertexBufferPtr->Color = inst.Color;
                m_QuadVertexBufferPtr->TexCoord = uvs[v];
                m_QuadVertexBufferPtr->TexIndex = resolvedTex;
                m_QuadVertexBufferPtr->TilingFactor = inst.TilingFactor;
                m_QuadVertexBufferPtr->EntityID = inst.EntityID;
                m_QuadVertexBufferPtr++;
            }
            m_QuadIndexCount += 6;
            m_Stats.QuadCount++;
            m_Stats.CPUQuadCount++;
        }
        return;
    }

    const float texIdx = texture ? ResolveTextureSlot(texture) : 0.0f;
    for (uint32_t i = 0; i < count; ++i)
    {
        if (m_QuadInstances.Num() >= MaxInstances)
            NextBatch();
        QuadInstanceData2D copy = instances[i];
        if (texture)
            copy.TexIndex = texIdx;
        m_QuadInstances.Add(copy);
        m_Stats.QuadCount++;
        m_Stats.GPUInstanceCount++;
    }
}

void RenderBatcher::DrawCircleInstanced(const CircleInstanceData2D &instance)
{
    if (m_CircleInstances.Num() >= MaxInstances)
        FlushGPUCircleInstances();

    m_CircleInstances.Add(instance);
    m_Stats.CircleCount++;
    m_Stats.GPUInstanceCount++;
}

void RenderBatcher::DrawInstancedCircles(const CircleInstanceData2D *instances, uint32_t count)
{
    if (!instances || count == 0)
        return;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (m_CircleInstances.Num() >= MaxInstances)
            FlushGPUCircleInstances();
        m_CircleInstances.Add(instances[i]);
        m_Stats.CircleCount++;
        m_Stats.GPUInstanceCount++;
    }
}

void RenderBatcher::DrawTriangle(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector4 &color)
{
    if (m_QuadIndexCount + 6 > MaxIndices)
        NextBatch();

    const TEVector2 pts[4] = {p1, p2, p3, p3};
    for (int i = 0; i < 4; ++i)
    {
        m_QuadVertexBufferPtr->Position = TEVector(pts[i].x, pts[i].y, 0.0f);
        m_QuadVertexBufferPtr->Color = color;
        m_QuadVertexBufferPtr->TexCoord = TEVector2(0.0f, 0.0f);
        m_QuadVertexBufferPtr->TexIndex = 0.0f;
        m_QuadVertexBufferPtr->TilingFactor = 1.0f;
        m_QuadVertexBufferPtr->EntityID = -1;
        m_QuadVertexBufferPtr++;
    }

    m_QuadIndexCount += 6;
    m_Stats.TriangleCount++;
}

void RenderBatcher::FlushCPUQuads()
{
    if (m_QuadIndexCount == 0)
        return;

    uint32_t dataSize = (uint32_t)((uint8_t *)m_QuadVertexBufferPtr - (uint8_t *)m_QuadVertexBufferBase);
    m_QuadVB->SetData(m_QuadVertexBufferBase, dataSize);

    if (!m_WhiteTexture)
    {
        uint32_t whiteData = 0xffffffff;
        m_WhiteTexture = Texture::Create(1, 1, &whiteData);
        if (m_WhiteTexture)
            m_TextureSlots[0] = m_WhiteTexture;
    }

    for (uint32_t i = 0; i < m_TextureSlotIndex; i++)
    {
        if (m_TextureSlots[i])
            m_TextureSlots[i]->Bind(i);
    }

    if (!m_QuadShader)
        m_QuadShader = ShaderLibrary::CreateBatch2DShader();

    if (m_QuadShader && m_QuadVA)
    {
        m_QuadShader->Bind();
        ShaderLibrary::SetViewProjection(m_QuadShader.get(), m_ViewProjection);

        for (int i = 0; i < static_cast<int>(MaxTextureSlots); ++i)
            m_QuadShader->SetUniform1i(TEString("u_Textures[") + TEString::FromInt64(i) + "]", i);

        m_QuadVA->Bind();
        RenderCommand::DrawIndexed(m_QuadVA->GetRendererID(), m_QuadIndexCount);
        m_Stats.DrawCalls++;
    }
}

void RenderBatcher::FlushGPUQuadInstances()
{
    if (m_QuadInstances.IsEmpty() || !m_InstancedQuadVA || !m_QuadInstanceVB)
        return;

    const uint32_t instanceCount = TECast<uint32_t>(m_QuadInstances.Num());
    m_QuadInstanceVB->SetData(m_QuadInstances.GetData(),
                              TECast<uint32_t>(instanceCount * sizeof(QuadInstanceData2D)));

    if (!m_WhiteTexture)
    {
        uint32_t whiteData = 0xffffffff;
        m_WhiteTexture = Texture::Create(1, 1, &whiteData);
        if (m_WhiteTexture)
            m_TextureSlots[0] = m_WhiteTexture;
    }

    for (uint32_t i = 0; i < m_TextureSlotIndex; i++)
    {
        if (m_TextureSlots[i])
            m_TextureSlots[i]->Bind(i);
    }

    if (!m_InstancedQuadShader)
        m_InstancedQuadShader = ShaderLibrary::CreateInstanced2DShader();

    if (m_InstancedQuadShader)
    {
        m_InstancedQuadShader->Bind();
        ShaderLibrary::SetViewProjection(m_InstancedQuadShader.get(), m_ViewProjection);

        for (int i = 0; i < static_cast<int>(MaxTextureSlots); ++i)
            m_InstancedQuadShader->SetUniform1i(TEString("u_Textures[") + TEString::FromInt64(i) + "]", i);

        m_InstancedQuadVA->Bind();
        RenderCommand::DrawIndexedInstanced(m_InstancedQuadVA->GetRendererID(), 6, instanceCount);
        m_Stats.DrawCalls++;
        m_Stats.InstancedDrawCalls++;
    }

    m_QuadInstances.Empty();
}

void RenderBatcher::FlushGPUCircleInstances()
{
    if (m_CircleInstances.IsEmpty() || !m_InstancedCircleVA || !m_CircleInstanceVB)
        return;

    const uint32_t instanceCount = TECast<uint32_t>(m_CircleInstances.Num());
    m_CircleInstanceVB->SetData(m_CircleInstances.GetData(),
                                TECast<uint32_t>(instanceCount * sizeof(CircleInstanceData2D)));

    if (!m_InstancedCircleShader)
        m_InstancedCircleShader = ShaderLibrary::CreateInstancedCircle2DShader();

    if (m_InstancedCircleShader)
    {
        m_InstancedCircleShader->Bind();
        ShaderLibrary::SetViewProjection(m_InstancedCircleShader.get(), m_ViewProjection);

        m_InstancedCircleVA->Bind();
        RenderCommand::DrawIndexedInstanced(m_InstancedCircleVA->GetRendererID(), 6, instanceCount);
        m_Stats.DrawCalls++;
        m_Stats.InstancedDrawCalls++;
    }

    m_CircleInstances.Empty();
}

void RenderBatcher::FlushTriangles()
{
    if (m_TriangleVertices.IsEmpty() || !m_TriangleVA || !m_TriangleVB)
        return;

    const uint32_t vertexCount = TECast<uint32_t>(m_TriangleVertices.Num());
    m_TriangleVB->SetData(m_TriangleVertices.GetData(), TECast<uint32_t>(vertexCount * sizeof(TriangleVertex)));

    if (!m_TriangleShader)
        m_TriangleShader = ShaderLibrary::CreateColorShader();

    if (m_TriangleShader)
    {
        m_TriangleShader->Bind();
        ShaderLibrary::SetViewProjection(m_TriangleShader.get(), m_ViewProjection);
        ShaderLibrary::SetTransform(m_TriangleShader.get(), TEMatrix4(1.0f));
        ShaderLibrary::SetColor(m_TriangleShader.get(), TEVector4(1.0f, 1.0f, 1.0f, 1.0f));

        m_TriangleVA->Bind();
        RenderCommand::DrawIndexed(m_TriangleVA->GetRendererID(), vertexCount);
        m_Stats.DrawCalls++;
    }

    m_TriangleVertices.Empty();
}

void RenderBatcher::Flush()
{
    TE_PROFILE_CATEGORY("Render", "RenderBatcher::Flush");
    TE_GPU_PROFILE_SCOPE("RenderBatcher::Flush");
    // 1. Flush dynamic CPU quad batch
    FlushCPUQuads();

    // 2. Flush GPU instanced quads & SDF circles
    FlushGPUQuadInstances();
    FlushGPUCircleInstances();

    // 3. Flush dynamic CPU triangle batch
    FlushTriangles();

    // 4. Flush custom / instanced draw commands
    if (m_DrawCommands.GetSize() > 0)
    {
        m_DrawCommands.SortBy(
            [](const BatchDrawCommand &a, const BatchDrawCommand &b)
            {
                if (a.blendMode != b.blendMode)
                    return a.blendMode < b.blendMode;
                void *shaderA = (a.material && a.material->GetShader()) ? a.material->GetShader().get() : nullptr;
                void *shaderB = (b.material && b.material->GetShader()) ? b.material->GetShader().get() : nullptr;
                return shaderA < shaderB;
            });

        TERef<Material> lastMaterial = nullptr;
        int lastBlendMode = 0;

        RenderCommand::SetBlendMode(0);

        static TERef<Material> s_DefaultMaterial = nullptr;
        if (!s_DefaultMaterial)
        {
            auto sh = ShaderLibrary::CreateColorShader();
            if (sh)
                s_DefaultMaterial = CreateRef<Material>(sh);
        }

        for (const auto &cmd : m_DrawCommands)
        {
            TERef<Material> mat = cmd.material ? cmd.material : s_DefaultMaterial;
            if (!mat || !mat->GetShader() || !cmd.vertexArray)
                continue;

            if (cmd.blendMode != lastBlendMode)
            {
                RenderCommand::SetBlendMode(cmd.blendMode);
                lastBlendMode = cmd.blendMode;
            }

            if (!lastMaterial || mat != lastMaterial)
            {
                mat->GetShader()->Bind();
                ShaderLibrary::SetViewProjection(mat->GetShader().get(), m_ViewProjection);
                lastMaterial = mat;
            }
            mat->ApplyUniforms();

            ShaderLibrary::SetTransform(mat->GetShader().get(), cmd.transform);
            ShaderLibrary::SetColor(mat->GetShader().get(), cmd.color);
            cmd.vertexArray->Bind();
            if (cmd.instanceCount > 1)
            {
                RenderCommand::DrawIndexedInstanced(cmd.vertexArray->GetRendererID(), cmd.indexCount,
                                                    cmd.instanceCount);
                m_Stats.InstancedDrawCalls++;
                m_Stats.GPUInstanceCount += cmd.instanceCount;
            }
            else
            {
                RenderCommand::DrawIndexed(cmd.vertexArray->GetRendererID(), cmd.indexCount);
            }

            m_Stats.DrawCalls++;
        }

        RenderCommand::SetBlendMode(0);
        m_DrawCommands.Empty();
    }

    uint32 triangles = m_Stats.QuadCount * 2 + m_Stats.CircleCount * 2 + m_Stats.TriangleCount;
    uint32 vertices = m_Stats.QuadCount * 4 + m_Stats.CircleCount * 4 + m_Stats.TriangleCount * 3;
    Instrumentor::Get().RecordRenderStats(m_Stats.DrawCalls, triangles, vertices);

    // Reset CPU/GPU batch accumulators so mid-frame flushes (e.g. blend-mode switches)
    // do not re-submit already-drawn geometry on subsequent Flush() calls.
    StartBatch();
}

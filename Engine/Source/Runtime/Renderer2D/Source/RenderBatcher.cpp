#include "PreRequisites.h"
#include "RenderBatcher.hpp"
#include "Renderer2D.hpp"
#include "Layers/ProfilingLayer.hpp"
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
}

void RenderBatcher::NextBatch()
{
    Flush();
    StartBatch();
}

void RenderBatcher::Submit(const TERef<VertexArray> &vao, const TERef<Material> &material, const TEMatrix4 &transform,
                           uint32_t indexCount, int blendMode, const TEColor &color)
{
    m_DrawCommands.Add({vao, material, transform, color, indexCount, blendMode});
}

void RenderBatcher::DrawQuad(const TEMatrix4 &transform, const TEVector4 &color, int entityID)
{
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
}

void RenderBatcher::DrawQuad(const TEMatrix4 &transform, const TERef<Texture> &texture, float tilingFactor,
                             const TEVector4 &tintColor, int entityID)
{
    constexpr size_t quadVertexCount = 4;
    constexpr TEVector2 textureCoords[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};

    if (m_QuadIndexCount >= MaxIndices)
        NextBatch();

    float textureIndex = 0.0f;
    if (texture)
    {
        for (uint32_t i = 1; i < m_TextureSlotIndex; i++)
        {
            if (m_TextureSlots[i] == texture)
            {
                textureIndex = (float)i;
                break;
            }
        }

        if (textureIndex == 0.0f)
        {
            if (m_TextureSlotIndex >= MaxTextureSlots)
                NextBatch();

            textureIndex = (float)m_TextureSlotIndex;
            m_TextureSlots[m_TextureSlotIndex] = texture;
            m_TextureSlotIndex++;
        }
    }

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
}

void RenderBatcher::DrawQuadSubRect(const TEMatrix4 &transform, const TERef<Texture> &texture, const TEVector4 &uvRect,
                                    const TEVector4 &tintColor, int entityID)
{
    constexpr size_t quadVertexCount = 4;
    const TEVector2 textureCoords[] = {
        {uvRect.x, uvRect.y}, {uvRect.z, uvRect.y}, {uvRect.z, uvRect.w}, {uvRect.x, uvRect.w}};

    if (m_QuadIndexCount >= MaxIndices)
        NextBatch();

    float textureIndex = 0.0f;
    if (texture)
    {
        for (uint32_t i = 1; i < m_TextureSlotIndex; i++)
        {
            if (m_TextureSlots[i] == texture)
            {
                textureIndex = (float)i;
                break;
            }
        }

        if (textureIndex == 0.0f)
        {
            if (m_TextureSlotIndex >= MaxTextureSlots)
                NextBatch();

            textureIndex = (float)m_TextureSlotIndex;
            m_TextureSlots[m_TextureSlotIndex] = texture;
            m_TextureSlotIndex++;
        }
    }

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
}

void RenderBatcher::Flush()
{
    // 1. Flush dynamic quad batch
    if (m_QuadIndexCount > 0)
    {
        uint32_t dataSize = (uint32_t)((uint8_t *)m_QuadVertexBufferPtr - (uint8_t *)m_QuadVertexBufferBase);
        m_QuadVB->SetData(m_QuadVertexBufferBase, dataSize);

        if (!m_WhiteTexture)
        {
            uint32_t whiteData = 0xffffffff;
            m_WhiteTexture = Texture::Create(1, 1, &whiteData);
            if (m_WhiteTexture)
            {
                m_TextureSlots[0] = m_WhiteTexture;
            }
        }

        // Bind texture units 0..m_TextureSlotIndex
        for (uint32_t i = 0; i < m_TextureSlotIndex; i++)
        {
            if (m_TextureSlots[i])
                m_TextureSlots[i]->Bind(i);
        }

        if (!m_QuadShader)
            m_QuadShader = ShaderLibrary::CreateBatch2DShader();

        if (m_QuadShader)
        {
            m_QuadShader->Bind();
            ShaderLibrary::SetViewProjection(m_QuadShader.get(), m_ViewProjection);

            for (int i = 0; i < 16; ++i)
            {
                m_QuadShader->SetUniform1i(TEString("u_Textures[") + TEString::FromInt64(i) + "]", i);
            }

            if (m_QuadVA)
            {
                m_QuadVA->Bind();
                RenderCommand::DrawIndexed(m_QuadVA->GetRendererID(), m_QuadIndexCount);
                m_Stats.DrawCalls++;
            }
        }
    }

    // 2. Flush legacy individual draw commands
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
            RenderCommand::DrawIndexed(cmd.vertexArray->GetRendererID(), cmd.indexCount);

            m_Stats.DrawCalls++;
        }

        RenderCommand::SetBlendMode(0);
        m_DrawCommands.Empty();
    }

    if (auto *profiler = ProfilingLayer::GetInstance())
    {
        for (uint32_t i = 0; i < m_Stats.DrawCalls; ++i)
        {
            profiler->RecordDrawCall();
        }
        profiler->RecordTriangle(m_Stats.QuadCount * 2);
        profiler->RecordVertex(m_Stats.QuadCount * 4);
    }
}

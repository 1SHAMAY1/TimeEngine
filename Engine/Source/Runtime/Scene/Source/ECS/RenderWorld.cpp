#include "PreRequisites.h"
#include "ECS/RenderWorld.hpp"
#include "EntityManager.hpp"
#include "ComponentRegistry.hpp"
#include "TransformComponent.hpp"
#include "AmbientLightComponent.hpp"
#include "LightComponent.hpp"
#include "SpriteComponent.hpp"
#include "BoxComponent.hpp"
#include "CircleComponent.hpp"
#include "TriangleComponent.hpp"
#include "Line2DComponent.hpp"
#include "PlayerStartComponent.hpp"
#include "AssetManager.hpp"
#include "MaterialInstance.hpp"
#include "GameplayUtils.hpp"
#include "Time/Instrumentor.hpp"

RenderExtractorRegistry &RenderExtractorRegistry::Get()
{
    static RenderExtractorRegistry s_Instance;
    return s_Instance;
}

void RenderExtractorRegistry::RegisterExtractor(const TEString &name, RenderExtractorFn fn, const TEString &ownerPlugin)
{
    for (size_t i = 0; i < m_Extractors.Num(); ++i)
    {
        if (m_Extractors[i].Name == name)
        {
            m_Extractors[i].Extract = TEMove(fn);
            m_Extractors[i].OwnerPlugin = ownerPlugin;
            return;
        }
    }
    m_Extractors.Add({name, ownerPlugin, TEMove(fn)});
}

void RenderExtractorRegistry::UnregisterExtractor(const TEString &name)
{
    for (size_t i = m_Extractors.Num(); i > 0; --i)
    {
        if (m_Extractors[i - 1].Name == name)
        {
            m_Extractors.RemoveAt(i - 1);
            return;
        }
    }
}

void RenderExtractorRegistry::UnregisterByOwner(const TEString &ownerPlugin)
{
    if (ownerPlugin.IsEmpty())
        return;
    for (size_t i = m_Extractors.Num(); i > 0; --i)
    {
        if (m_Extractors[i - 1].OwnerPlugin == ownerPlugin)
        {
            m_Extractors.RemoveAt(i - 1);
        }
    }
}

RenderWorld::RenderWorld() { EnsureBuiltinExtractorsRegistered(); }

void RenderWorld::BeginExtract() { m_Frames[m_WriteIndex].Clear(); }

void RenderWorld::SwapBuffers()
{
    const uint32 prevWrite = m_WriteIndex;
    m_WriteIndex = m_ReadIndex;
    m_ReadIndex = prevWrite;
}

static bool IsComponentExtractedNatively(ComponentID cid)
{
    return cid == ComponentTypeID::Get<AmbientLightComponent>() || cid == ComponentTypeID::Get<LightComponent>() ||
           cid == ComponentTypeID::Get<SpriteComponent>() || cid == ComponentTypeID::Get<BoxComponent>() ||
           cid == ComponentTypeID::Get<CircleComponent>() || cid == ComponentTypeID::Get<TriangleComponent>() ||
           cid == ComponentTypeID::Get<Line2DComponent>() || cid == ComponentTypeID::Get<PlayerStartComponent>();
}

static TEMatrix4 ResolveFastWorldTransform(EntityManager &em, EntityID id, const TransformComponent *tc)
{
    if (!tc)
        return TEMatrix4(1.0f);
    if (tc->Parent == NullEntity)
        return tc->Transform.GetMatrix();
    return GameplayUtils::ResolveWorldTransform(em, Entity(id, &em));
}

static void ResolveSpriteAssetsCached(const SpriteComponent &sprite, uint64_t assetEpoch, TERef<Texture> &outTex,
                                      TERef<Material> &outMat, uint64_t &outSortKey)
{
    if (sprite.TextureRef)
    {
        outTex = sprite.TextureRef;
    }
    else
    {
        const bool texCacheValid = (sprite.CachedAssetEpoch == assetEpoch) &&
                                   (sprite.CachedTextureHandle == sprite.TextureHandle) &&
                                   (sprite.CachedTexturePath == sprite.TexturePath) &&
                                   (sprite.CachedResolvedTexture != nullptr || sprite.CachedTextureFailed);
        if (texCacheValid)
        {
            outTex = sprite.CachedResolvedTexture;
        }
        else
        {
            TERef<Texture> tex;
            if (sprite.TextureHandle != 0)
                tex = AssetManager::GetAsset<Texture>(sprite.TextureHandle);
            if (!tex && !sprite.TexturePath.empty())
            {
                AssetHandle h = AssetManager::LoadAsset(sprite.TexturePath);
                if (h != 0)
                    tex = AssetManager::GetAsset<Texture>(h);
            }
            sprite.CachedTextureHandle = sprite.TextureHandle;
            sprite.CachedTexturePath = sprite.TexturePath;
            sprite.CachedResolvedTexture = tex;
            sprite.CachedTextureFailed = (tex == nullptr);
            outTex = tex;
        }
    }

    if (sprite.MaterialHandle != 0)
    {
        const bool matCacheValid =
            (sprite.CachedAssetEpoch == assetEpoch) && (sprite.CachedMaterialHandle == sprite.MaterialHandle);
        if (matCacheValid)
        {
            outMat = sprite.CachedMaterialRef;
            outSortKey = sprite.CachedMaterialSortKey;
        }
        else
        {
            TERef<Material> mat = AssetManager::GetAsset<Material>(sprite.MaterialHandle);
            if (!mat)
            {
                if (auto inst = AssetManager::GetAsset<MaterialInstance>(sprite.MaterialHandle))
                    mat = inst->ResolveRootMaterial();
            }
            const uint64_t sortKey = mat ? mat->GetSortKey() : 0u;
            sprite.CachedMaterialHandle = sprite.MaterialHandle;
            sprite.CachedMaterialRef = mat;
            sprite.CachedMaterialSortKey = sortKey;
            outMat = mat;
            outSortKey = sortKey;
        }
    }
    else
    {
        outMat.Reset();
        outSortKey = 0u;
    }

    sprite.CachedAssetEpoch = assetEpoch;
}

static void EmitSpritePacket(EntityID id, const TEMatrix4 &worldTransform, const SpriteComponent &sprite,
                             uint64_t assetEpoch, RenderFrameData &frame)
{
    RenderPacket pkt;
    pkt.WorldTransform = TEMatrix4::Scale(worldTransform, TEVector(sprite.Size.x, sprite.Size.y, 1.0f));
    pkt.SourceEntity = id;
    ResolveSpriteAssetsCached(sprite, assetEpoch, pkt.TextureRef, pkt.MaterialRef, pkt.SortKey);
    pkt.Color = sprite.Color;
    TEVector4 uv = sprite.UVRect;
    if (sprite.FlipX)
    {
        float tmp = uv.x;
        uv.x = uv.z;
        uv.z = tmp;
    }
    // Images load top-down (v=0 is image top), while RenderBatcher maps uvRect.y
    // to the quad bottom (-0.5) and uvRect.w to top (+0.5); invert V by default so sprites sit upright.
    if (!sprite.FlipY)
    {
        float tmp = uv.y;
        uv.y = uv.w;
        uv.w = tmp;
    }
    pkt.Params0 = uv;
    pkt.Params1 = TEVector4(sprite.Size.x, sprite.Size.y, 0.0f, 0.0f);
    const bool isDefaultUV = (uv.x == 0.0f && uv.y == 0.0f && uv.z == 1.0f && uv.w == 1.0f);
    pkt.Kind = (pkt.TextureRef && !isDefaultUV) ? ERenderPacketKind::SubRectQuad : ERenderPacketKind::SpriteQuad;
    frame.Packets.Add(TEMove(pkt));
}

static void EmitAmbientLight(const AmbientLightComponent &amb, RenderFrameData &frame)
{
    frame.Ambient.SkyColor = amb.SkyColor;
    frame.Ambient.HorizonColor = amb.HorizonColor;
    frame.Ambient.GroundColor = amb.GroundColor;
    frame.Ambient.Intensity = amb.Intensity;
    frame.Ambient.HorizonHeight = amb.HorizonHeight;
    frame.Ambient.HorizonSpread = amb.HorizonSpread;
    frame.HasAmbient = true;
}

static void EmitPointOrAreaLight(const TEMatrix4 &worldTransform, const LightComponent &light, RenderFrameData &frame)
{
    RenderLightData ld;
    ld.Type = static_cast<ERenderLightType>(static_cast<uint8>(light.Type));
    ld.Position = TEVector(worldTransform.m[3][0], worldTransform.m[3][1], worldTransform.m[3][2]);
    ld.Direction = TEVector(light.Direction.x, light.Direction.y, 0.0f);
    ld.LineOffset = light.LineOffset;
    ld.Color = light.Color;
    ld.Intensity = light.Intensity;
    ld.Radius = light.Radius;
    ld.InnerAngle = light.InnerAngle;
    ld.OuterAngle = light.OuterAngle;
    ld.Width = light.Width;
    ld.FalloffExponent = light.FalloffExponent;
    ld.RotationRadians = Atan2(worldTransform.m[0][1], worldTransform.m[0][0]);
    frame.Lights.Add(ld);
}

static void EmitBoxPackets(EntityID id, const TEMatrix4 &worldTransform, const BoxComponent &box,
                           RenderFrameData &frame)
{
    if (!box.bIsVisible)
        return;
    if (box.bOutlineOnly)
    {
        const float hx = box.Size.x * 0.5f;
        const float hy = box.Size.y * 0.5f;
        const TEVector4 corners[4] = {worldTransform * TEVector4(-hx, -hy, 0.0f, 1.0f),
                                      worldTransform * TEVector4(hx, -hy, 0.0f, 1.0f),
                                      worldTransform * TEVector4(hx, hy, 0.0f, 1.0f),
                                      worldTransform * TEVector4(-hx, hy, 0.0f, 1.0f)};
        for (int c = 0; c < 4; ++c)
        {
            const TEVector4 &a = corners[c];
            const TEVector4 &b = corners[(c + 1) % 4];
            RenderPacket pkt;
            pkt.SourceEntity = id;
            pkt.Color = box.BaseColor;
            pkt.Params0 = TEVector4(a.x, a.y, b.x, b.y);
            pkt.Params1 = TEVector4(box.OutlineThickness, 0.0f, 0.0f, 0.0f);
            pkt.Kind = ERenderPacketKind::LineSegment;
            frame.Packets.Add(pkt);
        }
    }
    else
    {
        RenderPacket pkt;
        pkt.WorldTransform = TEMatrix4::Scale(worldTransform, TEVector(box.Size.x, box.Size.y, 1.0f));
        pkt.SourceEntity = id;
        pkt.Color = box.BaseColor;
        pkt.Kind = ERenderPacketKind::BoxShape;
        frame.Packets.Add(pkt);
    }
}

static void EmitCirclePacket(EntityID id, const TEMatrix4 &worldTransform, const CircleComponent &circle,
                             RenderFrameData &frame)
{
    if (!circle.bIsVisible)
        return;
    RenderPacket pkt;
    pkt.WorldTransform = worldTransform;
    pkt.SourceEntity = id;
    pkt.Color = circle.BaseColor;
    const float scaleX = worldTransform.m[0][0], scaleY = worldTransform.m[0][1], scaleZ = worldTransform.m[0][2];
    const float worldRadius = circle.Radius * Sqrt(scaleX * scaleX + scaleY * scaleY + scaleZ * scaleZ);
    pkt.Params1 = TEVector4(worldRadius, circle.OutlineThickness, circle.bOutlineOnly ? 1.0f : 0.0f, 0.0f);
    pkt.Kind = ERenderPacketKind::CircleShape;
    frame.Packets.Add(pkt);
}

static void EmitTrianglePackets(EntityID id, const TEMatrix4 &worldTransform, const TriangleComponent &tri,
                                RenderFrameData &frame)
{
    if (!tri.bIsVisible)
        return;
    TEVector4 w1 = worldTransform * TEVector4(tri.Point1.x, tri.Point1.y, 0.0f, 1.0f);
    TEVector4 w2 = worldTransform * TEVector4(tri.Point2.x, tri.Point2.y, 0.0f, 1.0f);
    TEVector4 w3 = worldTransform * TEVector4(tri.Point3.x, tri.Point3.y, 0.0f, 1.0f);
    if (tri.bOutlineOnly)
    {
        const TEVector4 pts[3] = {w1, w2, w3};
        for (int c = 0; c < 3; ++c)
        {
            const TEVector4 &a = pts[c];
            const TEVector4 &b = pts[(c + 1) % 3];
            RenderPacket pkt;
            pkt.SourceEntity = id;
            pkt.Color = tri.BaseColor;
            pkt.Params0 = TEVector4(a.x, a.y, b.x, b.y);
            pkt.Params1 = TEVector4(tri.OutlineThickness, 0.0f, 0.0f, 0.0f);
            pkt.Kind = ERenderPacketKind::LineSegment;
            frame.Packets.Add(pkt);
        }
    }
    else
    {
        RenderPacket pkt;
        pkt.SourceEntity = id;
        pkt.Color = tri.BaseColor;
        pkt.Params0 = TEVector4(w1.x, w1.y, w2.x, w2.y);
        pkt.Params1 = TEVector4(w3.x, w3.y, 0.0f, 0.0f);
        pkt.Kind = ERenderPacketKind::TriangleShape;
        frame.Packets.Add(pkt);
    }
}

static void EmitLine2DPackets(EntityID id, const TEMatrix4 &worldTransform, const Line2DComponent &line,
                              RenderFrameData &frame)
{
    if (!line.Visible)
        return;
    const auto &pts = line.GetPoints();
    const size_t n = pts.Num();
    if (n < 2)
        return;
    const size_t segCount = line.Closed ? n : (n - 1);
    for (size_t s = 0; s < segCount; ++s)
    {
        const TEVector2 &p0 = pts[s];
        const TEVector2 &p1 = pts[(s + 1) % n];
        TEVector4 w0 = worldTransform * TEVector4(p0.x, p0.y, 0.0f, 1.0f);
        TEVector4 w1 = worldTransform * TEVector4(p1.x, p1.y, 0.0f, 1.0f);
        RenderPacket pkt;
        pkt.SourceEntity = id;
        pkt.Color = line.Color;
        pkt.Params0 = TEVector4(w0.x, w0.y, w1.x, w1.y);
        pkt.Params1 = TEVector4(line.Width, 0.0f, 0.0f, 0.0f);
        pkt.Kind = ERenderPacketKind::LineSegment;
        frame.Packets.Add(pkt);
    }
}

static void EmitPlayerStartPackets(EntityID id, const TEMatrix4 &worldTransform, RenderFrameData &frame)
{
    RenderPacket circlePkt;
    circlePkt.WorldTransform = worldTransform;
    circlePkt.SourceEntity = id;
    circlePkt.Color = TEColor(0.2f, 0.8f, 1.0f, 0.8f);
    circlePkt.Params1 = TEVector4(0.4f, 0.0f, 0.0f, 0.0f);
    circlePkt.Kind = ERenderPacketKind::CircleShape;
    frame.Packets.Add(circlePkt);

    RenderPacket boxPkt;
    boxPkt.WorldTransform = TEMatrix4::Scale(worldTransform, TEVector(0.5f, 0.5f, 1.0f));
    boxPkt.SourceEntity = id;
    boxPkt.Color = TEColor(0.2f, 0.8f, 1.0f, 0.5f);
    boxPkt.Kind = ERenderPacketKind::BoxShape;
    frame.Packets.Add(boxPkt);
}

static void ExtractSingleEntity(EntityManager &em, EntityID id, RenderFrameData &frame,
                                const ComponentMask *hiddenMask)
{
    const uint64_t assetEpoch = AssetManager::GetCacheEpoch();
    const auto *tc = em.GetComponent<TransformComponent>(id);
    const TEMatrix4 worldTransform = ResolveFastWorldTransform(em, id, tc);

    if (!frame.HasAmbient && (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<AmbientLightComponent>())))
    {
        if (const auto *amb = em.GetComponent<AmbientLightComponent>(id))
            EmitAmbientLight(*amb, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<LightComponent>()))
    {
        if (const auto *light = em.GetComponent<LightComponent>(id))
            EmitPointOrAreaLight(worldTransform, *light, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<SpriteComponent>()))
    {
        if (const auto *sprite = em.GetComponent<SpriteComponent>(id))
            EmitSpritePacket(id, worldTransform, *sprite, assetEpoch, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<BoxComponent>()))
    {
        if (const auto *box = em.GetComponent<BoxComponent>(id))
            EmitBoxPackets(id, worldTransform, *box, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<CircleComponent>()))
    {
        if (const auto *circle = em.GetComponent<CircleComponent>(id))
            EmitCirclePacket(id, worldTransform, *circle, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<TriangleComponent>()))
    {
        if (const auto *tri = em.GetComponent<TriangleComponent>(id))
            EmitTrianglePackets(id, worldTransform, *tri, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<Line2DComponent>()))
    {
        if (const auto *line = em.GetComponent<Line2DComponent>(id))
            EmitLine2DPackets(id, worldTransform, *line, frame);
    }
    if (!hiddenMask || !hiddenMask->Test(ComponentTypeID::Get<PlayerStartComponent>()))
    {
        if (em.HasComponent<PlayerStartComponent>(id))
            EmitPlayerStartPackets(id, worldTransform, frame);
    }

    TEArray<ComponentID> compIDs;
    em.GetAllComponentIDs(id, compIDs);
    auto &registry = ComponentRegistry::Get();
    for (size_t i = 0; i < compIDs.Num(); ++i)
    {
        const ComponentID cid = compIDs[i];
        if (IsComponentExtractedNatively(cid))
            continue;
        if (hiddenMask && hiddenMask->Test(cid))
            continue;
        const ComponentMetadata *meta = registry.GetMetadataByID(cid);
        if (!meta || !meta->OnRender)
            continue;
        const void *comp = em.GetComponentRaw(id, cid);
        if (!comp)
            continue;
        ComponentRenderFn renderFn = meta->OnRender;
        frame.CustomCallbacks.Add(
            [renderFn, comp, worldTransform](Renderer2D *r) { renderFn(comp, r, worldTransform, nullptr); });
    }
}

static void ExtractAllArchetypesFast(EntityManager &em, RenderFrameData &frame, const ComponentMask *hiddenMask)
{
    const uint64_t assetEpoch = AssetManager::GetCacheEpoch();
    auto &registry = ComponentRegistry::Get();
    const auto &archetypes = em.GetArchetypes();

    const ComponentID idTransform = ComponentTypeID::Get<TransformComponent>();
    const ComponentID idAmbient = ComponentTypeID::Get<AmbientLightComponent>();
    const ComponentID idLight = ComponentTypeID::Get<LightComponent>();
    const ComponentID idSprite = ComponentTypeID::Get<SpriteComponent>();
    const ComponentID idBox = ComponentTypeID::Get<BoxComponent>();
    const ComponentID idCircle = ComponentTypeID::Get<CircleComponent>();
    const ComponentID idTri = ComponentTypeID::Get<TriangleComponent>();
    const ComponentID idLine2D = ComponentTypeID::Get<Line2DComponent>();
    const ComponentID idPlayerStart = ComponentTypeID::Get<PlayerStartComponent>();

    struct CustomRenderColumn
    {
        size_t ColumnIndex = 0;
        size_t Stride = 0;
        ComponentRenderFn RenderFn = nullptr;
    };
    TEArray<CustomRenderColumn> customCols;

    for (size_t a = 0; a < archetypes.Num(); ++a)
    {
        const Archetype &arch = archetypes[a];
        if (arch.EntityCount() == 0)
            continue;

        const bool hasAmbient = arch.HasComponent(idAmbient) && (!hiddenMask || !hiddenMask->Test(idAmbient));
        const bool hasLight = arch.HasComponent(idLight) && (!hiddenMask || !hiddenMask->Test(idLight));
        const bool hasSprite = arch.HasComponent(idSprite) && (!hiddenMask || !hiddenMask->Test(idSprite));
        const bool hasBox = arch.HasComponent(idBox) && (!hiddenMask || !hiddenMask->Test(idBox));
        const bool hasCircle = arch.HasComponent(idCircle) && (!hiddenMask || !hiddenMask->Test(idCircle));
        const bool hasTri = arch.HasComponent(idTri) && (!hiddenMask || !hiddenMask->Test(idTri));
        const bool hasLine2D = arch.HasComponent(idLine2D) && (!hiddenMask || !hiddenMask->Test(idLine2D));
        const bool hasPlayerStart =
            arch.HasComponent(idPlayerStart) && (!hiddenMask || !hiddenMask->Test(idPlayerStart));

        // Discover custom/plugin OnRender columns ONCE per archetype (zero per-entity heap allocations)
        customCols.Clear();
        const auto &typeInfos = arch.GetTypeInfos();
        for (size_t colIdx = 0; colIdx < typeInfos.Num(); ++colIdx)
        {
            const ComponentID cid = typeInfos[colIdx].ID;
            if (cid == idTransform || IsComponentExtractedNatively(cid))
                continue;
            if (hiddenMask && hiddenMask->Test(cid))
                continue;
            const ComponentMetadata *meta = registry.GetMetadataByID(cid);
            if (meta && meta->OnRender)
            {
                customCols.Add({colIdx, typeInfos[colIdx].Size, meta->OnRender});
            }
        }

        if (!hasAmbient && !hasLight && !hasSprite && !hasBox && !hasCircle && !hasTri && !hasLine2D &&
            !hasPlayerStart && customCols.IsEmpty())
            continue;

        const bool hasTransform = arch.HasComponent(idTransform);
        const size_t chunkCount = arch.GetChunkCount();

        for (size_t c = 0; c < chunkCount; ++c)
        {
            const ArchetypeChunk &chunk = arch.GetChunk(c);
            const uint32 rowCount = chunk.Count;
            if (rowCount == 0u)
                continue;

            const EntityID *ids = chunk.GetEntityArray();
            const TransformComponent *transforms = hasTransform ? arch.GetChunkColumnData<TransformComponent>(c) : nullptr;
            const AmbientLightComponent *ambients = hasAmbient ? arch.GetChunkColumnData<AmbientLightComponent>(c) : nullptr;
            const LightComponent *lights = hasLight ? arch.GetChunkColumnData<LightComponent>(c) : nullptr;
            const SpriteComponent *sprites = hasSprite ? arch.GetChunkColumnData<SpriteComponent>(c) : nullptr;
            const BoxComponent *boxes = hasBox ? arch.GetChunkColumnData<BoxComponent>(c) : nullptr;
            const CircleComponent *circles = hasCircle ? arch.GetChunkColumnData<CircleComponent>(c) : nullptr;
            const TriangleComponent *tris = hasTri ? arch.GetChunkColumnData<TriangleComponent>(c) : nullptr;
            const Line2DComponent *lines = hasLine2D ? arch.GetChunkColumnData<Line2DComponent>(c) : nullptr;

            for (uint32 row = 0; row < rowCount; ++row)
            {
                const EntityID id = ids[row];
                const TEMatrix4 worldTransform =
                    transforms ? ResolveFastWorldTransform(em, id, &transforms[row]) : TEMatrix4(1.0f);

                if (ambients && !frame.HasAmbient)
                    EmitAmbientLight(ambients[row], frame);
                if (lights)
                    EmitPointOrAreaLight(worldTransform, lights[row], frame);
                if (sprites)
                    EmitSpritePacket(id, worldTransform, sprites[row], assetEpoch, frame);
                if (boxes)
                    EmitBoxPackets(id, worldTransform, boxes[row], frame);
                if (circles)
                    EmitCirclePacket(id, worldTransform, circles[row], frame);
                if (tris)
                    EmitTrianglePackets(id, worldTransform, tris[row], frame);
                if (lines)
                    EmitLine2DPackets(id, worldTransform, lines[row], frame);
                if (hasPlayerStart)
                    EmitPlayerStartPackets(id, worldTransform, frame);

                for (size_t k = 0; k < customCols.Num(); ++k)
                {
                    const auto &cc = customCols[k];
                    const uint8 *colBase = static_cast<const uint8 *>(arch.GetChunkColumnDataRaw(c, cc.ColumnIndex));
                    if (!colBase)
                        continue;
                    const void *comp = colBase + (static_cast<size_t>(row) * cc.Stride);
                    ComponentRenderFn renderFn = cc.RenderFn;
                    frame.CustomCallbacks.Add(
                        [renderFn, comp, worldTransform](Renderer2D *r) { renderFn(comp, r, worldTransform, nullptr); });
                }
            }
        }
    }
}

void RenderWorld::EnsureBuiltinExtractorsRegistered()
{
    static bool s_Registered = false;
    if (s_Registered)
        return;
    s_Registered = true;

    RenderExtractorRegistry::Get().RegisterExtractor(
        "BuiltinSceneExtractor",
        [](EntityManager &em, RenderFrameData &frame, const ComponentMask *hiddenMask)
        { ExtractAllArchetypesFast(em, frame, hiddenMask); });
}

void RenderWorld::ExtractFrom(EntityManager &em, const ComponentMask *hiddenMask)
{
    TE_PROFILE_CATEGORY("Renderer", "RenderWorld::ExtractFrom");
    BeginExtract();
    RenderFrameData &writeFrame = m_Frames[m_WriteIndex];
    const auto &extractors = RenderExtractorRegistry::Get().GetExtractors();
    for (size_t i = 0; i < extractors.Num(); ++i)
    {
        if (extractors[i].Extract)
            extractors[i].Extract(em, writeFrame, hiddenMask);
    }

    // Sort extracted packets back-to-front by world Z (and SourceEntity for deterministic tie-breaking)
    // because archetype-chunk iteration order does not preserve painter's/depth order.
    if (writeFrame.Packets.Num() > 1)
    {
        writeFrame.Packets.SortBy(
            [](const RenderPacket &a, const RenderPacket &b)
            {
                const float za = a.WorldTransform.m[3][2];
                const float zb = b.WorldTransform.m[3][2];
                if (za != zb)
                    return za < zb;
                return a.SourceEntity < b.SourceEntity;
            });
    }
}

void RenderWorld::ExtractEntity(EntityManager &em, EntityID entityID, const ComponentMask *hiddenMask)
{
    TE_PROFILE_CATEGORY("Renderer", "RenderWorld::ExtractEntity");
    BeginExtract();
    if (em.IsValid(entityID))
        ExtractSingleEntity(em, entityID, m_Frames[m_WriteIndex], hiddenMask);
}

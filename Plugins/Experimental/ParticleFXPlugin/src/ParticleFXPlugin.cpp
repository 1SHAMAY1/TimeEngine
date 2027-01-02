#include "PreRequisites.h"
#include "ParticleFXPlugin.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "ECS/Query.hpp"
#include "ECS/SystemScheduler.hpp"
#include "EntityManager.hpp"
#include "Log.h"
#include "ParticleEmitterComponent.hpp"
#include "ParticleFXAsset.hpp"
#include "ParticleModuleAsset.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "PhysicsWorld.hpp"
#include "Renderer2D.hpp"
#include "SceneManager.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Threading/Threading.hpp"
#include "TransformComponent.hpp"
#include "Utils/TEFileSystem.hpp"

// ============================================================================
// ParticleFXSystem — Pointer-Stable Slot Pool & Pure ECS System
// ============================================================================
struct ParticleFXSlot
{
    TEMutex SlotMutex;
    ParticleEmitter Emitter;
    TEString LoadedPath;
    bool InUse = false;
};

static TEMutex s_SlotsMutex;
static TEArray<TEScope<ParticleFXSlot>> s_Slots;
static TEArray<uint32> s_FreeList;
static TEMutex s_TextureCacheMutex;
static TEMap<TEString, TERef<Texture>> s_TextureCache;
static uint64 s_TextureRegistryGen = 0;

void ParticleFXSystem::Register()
{
    SystemScheduler::Register("ParticleFXSystem", ESystemPhase::Logic, &ParticleFXSystem::UpdateSystem,
                              ETickMode::PerFrame, 0.0f);
}

void ParticleFXSystem::Unregister()
{
    SystemScheduler::Unregister("ParticleFXSystem");
    Shutdown();
}

void ParticleFXSystem::Shutdown()
{
    {
        TELockGuard<TEMutex> lock(s_SlotsMutex);
        s_Slots.Clear();
        s_FreeList.Clear();
    }
    {
        TELockGuard<TEMutex> lock(s_TextureCacheMutex);
        s_TextureCache.Clear();
    }
}

uint32 ParticleFXSystem::AcquireSlot()
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    if (!s_FreeList.IsEmpty())
    {
        uint32 idx = s_FreeList[s_FreeList.Num() - 1];
        s_FreeList.PopBack();
        if (idx < s_Slots.Num() && s_Slots[idx])
        {
            s_Slots[idx]->InUse = true;
            s_Slots[idx]->LoadedPath = "";
            s_Slots[idx]->Emitter.Reset();
            return idx;
        }
    }
    uint32 idx = static_cast<uint32>(s_Slots.Num());
    auto slot = CreateScope<ParticleFXSlot>();
    slot->InUse = true;
    s_Slots.Add(TEMove(slot));
    return idx;
}

void ParticleFXSystem::ReleaseSlot(uint32 slot)
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    if (slot == InvalidSlot || slot >= s_Slots.Num() || !s_Slots[slot] || !s_Slots[slot]->InUse)
        return;
    s_Slots[slot]->Emitter.Reset();
    s_Slots[slot]->LoadedPath = "";
    s_Slots[slot]->InUse = false;
    s_FreeList.Add(slot);
}

ParticleEmitter *ParticleFXSystem::GetEmitter(uint32 slot)
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    if (slot == InvalidSlot || slot >= s_Slots.Num() || !s_Slots[slot] || !s_Slots[slot]->InUse)
        return nullptr;
    return &s_Slots[slot]->Emitter;
}

TEMutex *ParticleFXSystem::GetSlotMutex(uint32 slot)
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    if (slot == InvalidSlot || slot >= s_Slots.Num() || !s_Slots[slot] || !s_Slots[slot]->InUse)
        return nullptr;
    return &s_Slots[slot]->SlotMutex;
}

bool ParticleFXSystem::LoadEffectIntoSlot(uint32 slot, const TEString &rawOrRelPath, const TEVector2 &warmupOrigin)
{
    if (rawOrRelPath.IsEmpty())
        return false;

    ParticleFXSlot *entryPtr = nullptr;
    {
        TELockGuard<TEMutex> lock(s_SlotsMutex);
        if (slot == InvalidSlot || slot >= s_Slots.Num() || !s_Slots[slot] || !s_Slots[slot]->InUse)
            return false;
        entryPtr = s_Slots[slot].get();
    }

    ParticleFXSlot &entry = *entryPtr;
    TELockGuard<TEMutex> slotLock(entry.SlotMutex);
    entry.Emitter.Reset();

    // Prefer pure-data ECS AssetWorld data when already loaded
    if (AssetRegistry::Exists(rawOrRelPath))
    {
        AssetHandle h = AssetRegistry::RegisterPath(rawOrRelPath);
        if (const ParticleFXAsset *assetData = AssetWorld::Get().GetData<ParticleFXAsset>(h))
        {
            entry.Emitter.Configure(assetData->Config);
            entry.Emitter.ReloadDependencies();
            entry.Emitter.CompileScripts();
            if (assetData->Config.WarmupTime > 0.0f)
            {
                const TEVector2 effectiveOrigin =
                    (assetData->Config.Space == EParticleSpace::Local) ? TEVector2(0.0f, 0.0f) : warmupOrigin;
                entry.Emitter.Warmup(assetData->Config.WarmupTime, effectiveOrigin);
            }
            entry.LoadedPath = rawOrRelPath;
            return true;
        }
    }

    if (!TEFileSystem::Exists(rawOrRelPath))
        return false;

    bool ok = entry.Emitter.LoadFromFile(rawOrRelPath);
    if (ok && entry.Emitter.GetConfig().WarmupTime > 0.0f)
    {
        const TEVector2 effectiveOrigin =
            (entry.Emitter.GetConfig().Space == EParticleSpace::Local) ? TEVector2(0.0f, 0.0f) : warmupOrigin;
        entry.Emitter.Warmup(entry.Emitter.GetConfig().WarmupTime, effectiveOrigin);
    }
    entry.LoadedPath = ok ? rawOrRelPath : TEString("");
    return ok;
}

TEString ParticleFXSystem::GetLoadedPath(uint32 slot)
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    if (slot == InvalidSlot || slot >= s_Slots.Num() || !s_Slots[slot] || !s_Slots[slot]->InUse)
        return "";
    return s_Slots[slot]->LoadedPath;
}

uint32 ParticleFXSystem::GetActiveSlotCount()
{
    TELockGuard<TEMutex> lock(s_SlotsMutex);
    uint32 count = 0;
    for (size_t i = 0; i < s_Slots.Num(); ++i)
    {
        if (s_Slots[i] && s_Slots[i]->InUse)
            ++count;
    }
    return count;
}

TERef<Texture> ParticleFXSystem::ResolveTexture(const TEString &path, const TEString &sourceDir)
{
    if (path.IsEmpty())
        return nullptr;

    {
        TELockGuard<TEMutex> lock(s_TextureCacheMutex);
        uint64 regGen = AssetRegistry::GetGeneration();
        if (regGen != s_TextureRegistryGen)
        {
            s_TextureRegistryGen = regGen;
            TEArray<TEString> stale;
            for (const auto &kv : s_TextureCache)
            {
                if (!kv.second || kv.second->GetRendererID() == 0)
                    stale.Add(kv.first);
            }
            for (size_t i = 0; i < stale.Num(); ++i)
                s_TextureCache.Remove(stale[i]);
        }

        if (TERef<Texture> *found = s_TextureCache.Find(path))
            return *found;
    }

    TEString normalized = path.Replace("\\", "/");
    TEString stripped = ParticleEmitter::StripLeadingAssetsPrefix(normalized);

    TEString resolved = normalized;
    if (!TEFileSystem::Exists(resolved) && !sourceDir.IsEmpty())
    {
        TEString cand = sourceDir / normalized;
        if (TEFileSystem::Exists(cand))
            resolved = cand;
        else if (stripped != normalized)
        {
            TEString strippedCand = sourceDir / stripped;
            if (TEFileSystem::Exists(strippedCand))
                resolved = strippedCand;
        }
    }
    if (!TEFileSystem::Exists(resolved))
    {
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty())
        {
            TEString strippedCand = assetDir / stripped;
            if (TEFileSystem::Exists(strippedCand))
                resolved = strippedCand;
            else
            {
                TEString rawCand = assetDir / normalized;
                if (TEFileSystem::Exists(rawCand))
                    resolved = rawCand;
            }
        }
    }
    if (!TEFileSystem::Exists(resolved))
    {
        TELockGuard<TEMutex> lock(s_TextureCacheMutex);
        s_TextureCache[path] = nullptr;
        return nullptr;
    }

    // Dereference Texture2D .teasset -> ImagePath
    if (resolved.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
    {
        TEString imagePath;
        TEString baseDir = resolved.GetParentPath();
        TEFileSystem::ForEachLine(resolved,
                                  [&imagePath](const TEString &line) -> bool
                                  {
                                      TEString t = line.Trim();
                                      if (t.StartsWith("ImagePath: "))
                                      {
                                          imagePath = t.Mid(11).Trim();
                                          return false;
                                      }
                                      if (t.StartsWith("TexturePath: "))
                                      {
                                          imagePath = t.Mid(13).Trim();
                                          return false;
                                      }
                                      return true;
                                  });
        if (!imagePath.IsEmpty())
        {
            if (!TEFileSystem::Exists(imagePath) && !baseDir.IsEmpty())
            {
                TEString cand = baseDir / imagePath;
                if (TEFileSystem::Exists(cand))
                    imagePath = cand;
            }
            resolved = imagePath;
        }
    }

    TERef<Texture> tex = TEFileSystem::Exists(resolved) ? CreateRef<Texture>(resolved) : nullptr;
    if (tex && tex->GetRendererID() == 0)
        tex = nullptr;
    {
        TELockGuard<TEMutex> lock(s_TextureCacheMutex);
        s_TextureCache[path] = tex;
    }
    return tex;
}

void ParticleFXSystem::ClearTextureCache()
{
    TELockGuard<TEMutex> lock(s_TextureCacheMutex);
    s_TextureCache.Clear();
}

void ParticleFXSystem::UpdateSystem(EntityManager &em, float dt)
{
    if (dt <= 0.0f)
        return;

    auto activeScene = SceneManager::Get().GetActiveScene();
    PhysicsWorld *scenePhysics = activeScene ? activeScene->GetPhysicsWorld().get() : nullptr;

    ComponentQuery<TransformComponent, ParticleEmitterComponent> query(em);
    query.ForEach(
        [dt, scenePhysics](EntityID, TransformComponent &tc, ParticleEmitterComponent &comp)
        {
            const float scale = Max(0.0001f, comp.WorldScale * 0.01f);
            const TEVector2 worldSpawnOrigin(tc.Transform.Position.x / scale, tc.Transform.Position.y / scale);
            comp.LoadEffectIfNeeded(worldSpawnOrigin);
            ParticleEmitter *emInst = GetEmitter(comp.SimSlot);
            if (!emInst || !comp.AutoPlay)
                return;

            const bool isLocal = (emInst->GetConfig().Space == EParticleSpace::Local);
            const TEVector2 spawnOrigin = isLocal ? TEVector2(0.0f, 0.0f) : worldSpawnOrigin;
            if (TEMutex *slotMutex = GetSlotMutex(comp.SimSlot))
            {
                TELockGuard<TEMutex> slotLock(*slotMutex);
                emInst->Tick(dt, spawnOrigin, scenePhysics, scale);
            }
        });
}

void ParticleFXSystem::TickEditorPreview(ParticleEmitterComponent &comp, float dt)
{
    if (dt <= 0.0f)
        return;
    comp.LoadEffectIfNeeded();
    ParticleEmitter *emInst = GetEmitter(comp.SimSlot);
    if (emInst && comp.AutoPlay)
    {
        if (TEMutex *slotMutex = GetSlotMutex(comp.SimSlot))
        {
            TELockGuard<TEMutex> slotLock(*slotMutex);
            emInst->Tick(dt, TEVector2(0.0f, 0.0f), nullptr, Max(0.0001f, comp.WorldScale * 0.01f));
        }
    }
}

// ============================================================================
// Plugin Lifecycle & Pure-Data ECS Asset Registrations
// ============================================================================
void ParticleFXPlugin::OnLoad()
{
    TE_CORE_INFO("[ParticleFXPlugin] Loading Pure-Data ECS + DOD SoA ParticleFXPlugin v1.0...");
    auto &reg = ComponentRegistry::Get();
    reg.SetCurrentRegistrationPlugin("ParticleFXPlugin");
    reg.RegisterComponent<ParticleEmitterComponent>("ParticleEmitterComponent", "Particle Emitter");
    reg.RegisterProperty<ParticleEmitterComponent, TESoftObjectPtr<ParticleFXAsset>>(
        "ParticleEmitterComponent", "EffectAsset", "Effect Asset", "TESoftObjectPtr<ParticleFXAsset>",
        &ParticleEmitterComponent::EffectAsset, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "AutoPlay", "Auto Play", "bool",
                                                         &ParticleEmitterComponent::AutoPlay, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bPreviewInEditor",
                                                         "Preview In Editor", "bool",
                                                         &ParticleEmitterComponent::bPreviewInEditor, 0);
    reg.RegisterProperty<ParticleEmitterComponent, float>("ParticleEmitterComponent", "WorldScale", "World Scale",
                                                          "float", &ParticleEmitterComponent::WorldScale, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bShowFrame", "Show Frame", "bool",
                                                         &ParticleEmitterComponent::bShowFrame, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bShowFrameInGame",
                                                         "Show Frame in Game", "bool",
                                                         &ParticleEmitterComponent::bShowFrameInGame, 0);
    reg.RegisterProperty<ParticleEmitterComponent, TEColor>("ParticleEmitterComponent", "FrameColor", "Frame Color",
                                                            "TEColor", &ParticleEmitterComponent::FrameColor, 0);
    reg.SetComponentCategory("ParticleEmitterComponent", "VFX");
    reg.SetCurrentRegistrationPlugin("");

    // Register ParticleEmitterComponent methods into TEReflectionRegistry for TScript & reflection calls
    {
        auto &refl = TEReflectionRegistry::Get();
        refl.SetRegistrationOwner("ParticleFXPlugin");
        refl.SetRegistrationOwnerIsPlugin(true);

        TEClass *compCls = refl.FindClassMutable("ParticleEmitterComponent");
        if (!compCls)
        {
            TEClass newCls("ParticleEmitterComponent", "", sizeof(ParticleEmitterComponent));
            refl.RegisterType(newCls);
            compCls = refl.FindClassMutable("ParticleEmitterComponent");
        }
        if (compCls)
        {
            auto addIfMissing = [&](TEFunctionDesc &&desc)
            {
                if (!compCls->FindMethod(desc.Name))
                    compCls->AddMethod(TEMove(desc));
            };
            addIfMissing(MakeFunctionDesc("Play", &ParticleEmitterComponent::Play));
            addIfMissing(MakeFunctionDesc("Stop", &ParticleEmitterComponent::Stop));
            addIfMissing(MakeFunctionDesc("Burst", &ParticleEmitterComponent::Burst));
            addIfMissing(MakeFunctionDesc("TriggerEvent", &ParticleEmitterComponent::TriggerEvent));
            addIfMissing(MakeFunctionDesc("TriggerEventAt", &ParticleEmitterComponent::TriggerEventAt));
            addIfMissing(MakeFunctionDesc("Reset", &ParticleEmitterComponent::Reset));
            addIfMissing(MakeFunctionDesc("SetEffectAssetPath", &ParticleEmitterComponent::SetEffectAssetPath));
            addIfMissing(MakeFunctionDesc("GetActiveParticleCount", &ParticleEmitterComponent::GetActiveParticleCount));
            addIfMissing(MakeFunctionDesc("GetPhysicsBodyCount", &ParticleEmitterComponent::GetPhysicsBodyCount));
            addIfMissing(MakeFunctionDesc("IsPlaying", &ParticleEmitterComponent::IsPlaying));
            addIfMissing(MakeFunctionDesc("SetWorldScale", &ParticleEmitterComponent::SetWorldScale));
        }

        // Register ParticleEmitter native script bridge (emit_event / emit_event_at inside ParticleFX & ParticleModule)
        TEClass emCls("ParticleEmitter", "", sizeof(ParticleEmitter));
        emCls.AddMethod(MakeFunctionDesc("emit_event", &ParticleEmitter::EmitScriptEvent));
        emCls.AddMethod(MakeFunctionDesc("emit_event_at", &ParticleEmitter::EmitScriptEventAt));
        refl.RegisterType(emCls);

        refl.SetRegistrationOwnerIsPlugin(false);
        refl.SetRegistrationOwner("");
    }

    ParticleFXSystem::Register();
}

void ParticleFXPlugin::OnUnload()
{
    TE_CORE_INFO("[ParticleFXPlugin] Unloading ParticleFXPlugin...");
    ParticleFXSystem::Unregister();
    TEReflectionRegistry::Get().UnregisterByOwner("ParticleFXPlugin");
    ComponentRegistry::Get().UnregisterPlugin("ParticleFXPlugin");
}

void ParticleFXPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    TEColor bgCol = TEColor::FromRGBA8(10, 18, 46, 255);
    TEColor borderCol = TEColor::FromRGBA8(117, 118, 255, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    TEVector2 nz1(min.x + 8.0f, max.y - 8.0f), nz2(min.x + 16.0f, max.y - 12.0f), nz3(min.x + 12.0f, max.y - 16.0f);
    dl.AddTriangleFilled(nz1, nz2, nz3, TEColor::FromRGBA8(85, 112, 225, 255));

    dl.AddLine(TEVector2(min.x + 15.0f, max.y - 15.0f), TEVector2(min.x + 25.0f, min.y + 20.0f),
               TEColor::FromRGBA8(117, 118, 255, 136), 1.2f);
    dl.AddLine(TEVector2(min.x + 16.0f, max.y - 13.0f), TEVector2(min.x + 36.0f, min.y + 26.0f),
               TEColor::FromRGBA8(110, 203, 253, 136), 1.2f);

    auto DrawStar = [&](const TEVector2 &p, float32 s, const TEColor &col)
    {
        dl.AddLine(TEVector2(p.x - s, p.y), TEVector2(p.x + s, p.y), col, 1.5f);
        dl.AddLine(TEVector2(p.x, p.y - s), TEVector2(p.x, p.y + s), col, 1.5f);
        dl.AddCircleFilled(p, 1.5f, TEColor::FromRGBA8(255, 255, 255, 255));
    };

    DrawStar(TEVector2(min.x + 26.0f, min.y + 16.0f), 6.0f, TEColor::FromRGBA8(167, 234, 255, 255));
    DrawStar(TEVector2(min.x + 36.0f, min.y + 22.0f), 4.5f, TEColor::FromRGBA8(117, 118, 255, 255));
    DrawStar(TEVector2(min.x + 32.0f, min.y + 35.0f), 3.5f, TEColor::FromRGBA8(168, 121, 253, 255));
    dl.AddCircleFilled(TEVector2(min.x + 20.0f, min.y + 26.0f), 1.5f, TEColor::FromRGBA8(167, 234, 254, 255));
}

static AssetTypeDescriptor MakeParticleFXDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleFX";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<ParticleFXAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "ParticleFXPlugin/ParticleFXIcon";
    desc.DefaultHoverDescription = "Pure-Data ECS Particle FX Emitter Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<ParticleFXAsset>(h);
        if (!data)
            data = w.AddData<ParticleFXAsset>(h);
        return data && ParticleFXAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<ParticleFXAsset>(h);
        return data && ParticleFXAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<ParticleFXAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<ParticleFXAsset>(dst);
        if (!dstData)
            dstData = w.AddData<ParticleFXAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<ParticleFXAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewParticleFX" : name;
        data->Config.Name = data->Name;
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeParticleModuleDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleModule";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<ParticleModuleAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "ParticleFXPlugin/ParticleModuleIcon";
    desc.DefaultHoverDescription = "Pure-Data ECS TScript Particle Module Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<ParticleModuleAsset>(h);
        if (!data)
            data = w.AddData<ParticleModuleAsset>(h);
        return data && ParticleModuleAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<ParticleModuleAsset>(h);
        return data && ParticleModuleAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<ParticleModuleAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<ParticleModuleAsset>(dst);
        if (!dstData)
            dstData = w.AddData<ParticleModuleAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<ParticleModuleAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewParticleModule" : name;
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeParticleParamCollectionDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleParamCollection";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<ParticleParamCollectionAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "ParticleFXPlugin/ParticleParamCollectionIcon";
    desc.DefaultHoverDescription = "Pure-Data ECS Global Particle FX Parameter Collection (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<ParticleParamCollectionAsset>(h);
        if (!data)
            data = w.AddData<ParticleParamCollectionAsset>(h);
        return data && data->LoadFromFile(path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<ParticleParamCollectionAsset>(h);
        if (data && data->SaveToFile(path))
        {
            ParticleParamCollection::NotifyModified();
            return true;
        }
        return false;
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<ParticleParamCollectionAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<ParticleParamCollectionAsset>(dst);
        if (!dstData)
            dstData = w.AddData<ParticleParamCollectionAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<ParticleParamCollectionAsset>(h);
        if (!data)
            return false;
        data->Collection.m_Name = name.IsEmpty() ? "NewParticleParamCollection" : name;
        return true;
    };
    return desc;
}

// ============================================================================
// Automated Unit Tests (ECS, Shapes, Bursts, Trails, Curves, PhysicsWorld)
// ============================================================================
TE_TEST_CASE(ParticleFX, SoAPool_SpawnTickCollisionAndSwapPop)
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_UnitTest";
    cfg.MaxParticles = 64;
    cfg.SpawnRate = 0.0f;
    cfg.LifetimeMin = 0.5f;
    cfg.LifetimeMax = 0.5f;
    cfg.InitialVelocity = TEVector2(0.0f, -100.0f);
    cfg.VelocitySpread = 0.0f;
    cfg.Gravity = TEVector2(0.0f, -100.0f);
    cfg.EnableCollision = true;
    cfg.CollisionFloorY = -5.0f;
    cfg.Restitution = 0.5f;

    ParticleEmitter emitter(cfg);
    emitter.EmitBurst(16, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 16u);

    emitter.Tick(0.1f, TEVector2(0.0f, 0.0f));
    TE_CHECK(emitter.GetEvents().GetCount() > 0u);

    emitter.Tick(0.6f, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 0u);
}

TE_TEST_CASE(ParticleFX, Scalability_PotatoTierEnforcesHardCaps)
{
    ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier::Low);
    const auto &prof = ParticleEmitter::GetGlobalScalability();
    TE_CHECK_EQ(prof.MaxParticlesPerEmitter, 256u);
    TE_CHECK(prof.EnablePhysicsCollision == false);
    ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier::High);
}

TE_TEST_CASE(ParticleFX, Shapes_Bursts_DurationAndTrailRingBuffer)
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_ShapesAndBursts";
    cfg.Shape = EParticleShape::Circle;
    cfg.ShapeRadius = 40.0f;
    cfg.ShapeInnerRadius = 20.0f;
    cfg.SpawnRate = 0.0f;
    cfg.Duration = 1.0f;
    cfg.bLooping = false;
    cfg.LifetimeMin = 2.0f;
    cfg.LifetimeMax = 2.0f;
    cfg.RenderMode = EParticleRenderMode::Ribbon;
    cfg.TrailRecordInterval = 0.01f;
    cfg.BurstList.Add({0.05f, 8, 1, 0.5f});

    ParticleEmitter emitter(cfg);
    emitter.Tick(0.02f, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 0u);
    emitter.Tick(0.05f, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 8u);

    // Confirm trail ring buffer recorded multiple points
    emitter.Tick(0.05f, TEVector2(0.0f, 0.0f));
    TE_CHECK(emitter.GetParticles().GetTrailPointCount(0) >= 2u);

    // Confirm UV flipbook math (ComputeParticleUV returns (u0, v1, u1, v0) for top-down quad UV mapping)
    cfg.FlipBookGrid = TEVector2(2.0f, 2.0f);
    TEVector4 uv = ParticleEmitter::ComputeParticleUV(cfg, 3.0f, 0.0f);
    TE_CHECK(uv.x >= 0.49f && uv.y >= 0.99f && uv.z >= 0.99f && uv.w >= 0.49f && uv.w <= 0.51f);
}

TE_TEST_CASE(ParticleFX, Curves_AttractorsAndPhysicsWorldBodies)
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_CurvesPhysics";
    cfg.SpawnRate = 0.0f;
    cfg.LifetimeMin = 1.0f;
    cfg.LifetimeMax = 1.0f;
    cfg.SizeStart = 10.0f;
    cfg.SizeOverLife.AddKey(0.0f, 1.0f);
    cfg.SizeOverLife.AddKey(1.0f, 3.0f);
    cfg.ColorOverLife.AddKey(0.0f, TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    cfg.ColorOverLife.AddKey(1.0f, TEColor(0.0f, 0.0f, 1.0f, 0.0f));
    cfg.Gravity = TEVector2(0.0f, -200.0f);
    cfg.PhysicsMode = EParticlePhysicsMode::PhysicsBodies;
    cfg.EnableCollision = true;
    cfg.CollisionFloorY = -5.0f;
    cfg.ParticleCollisionRadius = 2.0f;
    cfg.Restitution = 0.6f;

    ParticleEmitter emitter(cfg);
    emitter.EmitBurst(4, TEVector2(0.0f, 10.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 4u);
    TE_CHECK_EQ(emitter.GetPhysicsBodyCount(), 4u);
    TE_CHECK(emitter.HasPhysicsWorld());

    emitter.Tick(0.1f, TEVector2(0.0f, 0.0f));
    TE_CHECK(emitter.GetParticles().Size[0] > 10.0f);
    emitter.Tick(1.2f, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 0u);
    TE_CHECK_EQ(emitter.GetPhysicsBodyCount(), 0u);
}

TE_TEST_CASE(ParticleFX, SceneRaycast_HitsPhysicsWorldFloor)
{
    PhysicsWorld world;
    RigidBody floor;
    floor.IsStatic = true;
    floor.Mass = 0.0f;
    floor.Position = TEVector2(0.0f, -0.5f);
    floor.Shape.type = CollisionType::AABB;
    floor.Shape.aabb.min = TEVector2(-10.0f, -0.1f);
    floor.Shape.aabb.max = TEVector2(10.0f, 0.1f);
    world.AddBody(floor);

    ParticleEmitterConfig cfg;
    cfg.Name = "FX_SceneRaycast";
    cfg.SpawnRate = 0.0f;
    cfg.LifetimeMin = 2.0f;
    cfg.LifetimeMax = 2.0f;
    cfg.InitialVelocity = TEVector2(0.0f, -300.0f);
    cfg.VelocitySpread = 0.0f;
    cfg.Gravity = TEVector2(0.0f, 0.0f);
    cfg.PhysicsMode = EParticlePhysicsMode::SceneRaycast;
    cfg.Restitution = 0.8f;

    ParticleEmitter emitter(cfg);
    emitter.EmitBurst(2, TEVector2(0.0f, 0.0f));
    emitter.Tick(0.25f, TEVector2(0.0f, 0.0f), &world, 0.01f);
    TE_CHECK(emitter.GetEvents().GetCount() > 0u);
}

TE_TEST_CASE(ParticleFX, ECS_SlotPoolAndParamCollectionHotReload)
{
    uint32 slot = ParticleFXSystem::AcquireSlot();
    TE_CHECK(slot != ParticleFXSystem::InvalidSlot);
    TE_CHECK(ParticleFXSystem::GetEmitter(slot) != nullptr);
    ParticleFXSystem::ReleaseSlot(slot);
    TE_CHECK(ParticleFXSystem::GetEmitter(slot) == nullptr);

    uint64 before = ParticleParamCollection::GetGlobalVersion();
    ParticleParamCollection::NotifyModified();
    TE_CHECK(ParticleParamCollection::GetGlobalVersion() == before + 1);
}

TE_TEST_CASE(ParticleFX, ParamCollection_TypedRoundTripAndDataAssetParity)
{
    const TEString path = "Artifacts/Intermediate/Test_ParticleParams.teasset";
    ParticleParamCollection src;
    src.m_Name = "PC_TestTyped";
    src.SetFloat("wind_strength", 24.5f);
    src.SetInt("burst_count", 16);
    src.SetBool("use_vortex", true);
    src.SetVec2("wind_dir", TEVector2(0.75f, -0.25f));
    src.SetVec3("force_axis", TEVector(0.0f, 1.0f, 0.5f));
    src.SetVec4("uv_rect", TEVector4(0.0f, 0.0f, 0.5f, 0.5f));
    src.SetColor("spark_tint", TEColor(1.0f, 0.5f, 0.1f, 1.0f));
    src.SetAssetPath("sprite_tex", "Texture2D", "Resources/Assets/Textures/Spark.png");
    src.SetAssetPath("flipbook_ref", "FlipBookAnimation", "Resources/Assets/VFX/Flame.teasset");
    src.SetAssetPath("override_mat", "Material", "Resources/Assets/Materials/Mat_Additive.teasset");

    TE_CHECK(src.SaveToFile(path));

    ParticleParamCollection dst;
    TE_CHECK(dst.LoadFromFile(path));
    TE_CHECK_EQ(dst.m_Name, TEString("PC_TestTyped"));

    float32 wind = 0.0f;
    int32 burst = 0;
    bool vortex = false;
    TEVector2 dir;
    TEVector axis;
    TEVector4 rect;
    TEColor tint;
    TEString texPath;
    TEString fbPath;
    TEString matPath;

    TE_CHECK(dst.TryGetFloat("wind_strength", wind) && fabsf(wind - 24.5f) < 0.001f);
    TE_CHECK_EQ(dst.GetFloatParams().Num(), 1u);
    TE_CHECK(dst.TryGetInt("burst_count", burst) && burst == 16);
    TE_CHECK(dst.TryGetBool("use_vortex", vortex) && vortex);
    TE_CHECK(dst.TryGetVec2("wind_dir", dir) && fabsf(dir.x - 0.75f) < 0.001f);
    TE_CHECK(dst.TryGetVec3("force_axis", axis) && fabsf(axis.z - 0.5f) < 0.001f);
    TE_CHECK(dst.TryGetVec4("uv_rect", rect) && fabsf(rect.w - 0.5f) < 0.001f);
    TE_CHECK(dst.TryGetColor("spark_tint", tint) && fabsf(tint.GetValue().g - 0.5f) < 0.001f);
    TE_CHECK(dst.TryGetAssetPath("sprite_tex", texPath) && texPath == "Resources/Assets/Textures/Spark.png");
    TE_CHECK(dst.TryGetAssetPath("flipbook_ref", fbPath) && fbPath == "Resources/Assets/VFX/Flame.teasset");
    TE_CHECK(dst.TryGetAssetPath("override_mat", matPath) &&
             matPath == "Resources/Assets/Materials/Mat_Additive.teasset");

    DataAsset da;
    TE_CHECK(da.LoadFromFile(path));
    TE_CHECK(fabsf(da.GetFloat("wind_strength", 0.0f) - 24.5f) < 0.001f);
    TE_CHECK_EQ(da.GetInt("burst_count", 0), 16);

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(ParticleFX, CustomEvents_TriggerAndSubEmitterReload)
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_EventTest";
    cfg.SpawnRate = 0.0f;
    cfg.CustomEvents.Add({"OnImpact", "", 12, true});
    ParticleEmitter emitter(cfg);
    // Triggers custom event cleanly even when sub-emitter path is empty
    emitter.TriggerEvent("OnImpact", TEVector2(15.0f, 25.0f));
    TE_CHECK(emitter.GetEvents().GetCount() == 1u);
    TE_CHECK(emitter.GetEvents().GetEvents()[0].Type == EParticleEventType::OnCustom);
}

TE_DEFINE_PLUGIN(ParticleFXPlugin)
TE_REGISTER_ASSET_TYPE(ParticleFX, MakeParticleFXDescriptor())
TE_REGISTER_ASSET_TYPE(ParticleModule, MakeParticleModuleDescriptor())
TE_REGISTER_ASSET_TYPE(ParticleParamCollection, MakeParticleParamCollectionDescriptor())

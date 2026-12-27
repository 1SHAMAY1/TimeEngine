#pragma once

#include "PreRequisites.h"
#include "ISavable.hpp"
#include "EntityManager.hpp"
#include "ECS/SystemScheduler.hpp"
#include "ECS/RenderWorld.hpp"
#include "Time/Ticker.hpp"
#include "TScriptInstance.hpp"

class PhysicsWorld;
class NetworkManager;

// Pure-ECS runtime Scene world (decoupled from OOP Asset base).
// Tracked in AssetWorld ECS chunks via AssetPayloadRef<Scene>.
TE_CLASS()
class TE_API Scene : public ISavable, public TEEnableSharedFromThis<Scene>
{
public:
    GENERATED_BODY(Scene)

    Scene();
    explicit Scene(const TEString &name);
    virtual ~Scene() = default;
    Scene(const Scene &) = delete;
    Scene &operator=(const Scene &) = delete;

    AssetHandle GetHandle() const { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    const TEString &GetAssetPath() const { return m_AssetPath; }
    void SetAssetPath(const TEString &path) { m_AssetPath = path; }

    // ISavable Overrides
    virtual TEString GetSavableID() const override { return "ActiveScene"; }
    virtual TEString GetSavableDisplayName() const override { return m_Name.empty() ? "Untitled Scene" : m_Name; }
    virtual TEString GetSavableType() const override { return "Scene"; }
    virtual TEString GetSavablePath() const override { return m_AssetPath; }
    virtual bool IsDirty() const override { return m_IsDirty; }
    virtual void MarkDirty(bool dirty = true) override;
    virtual bool Save() override;

    static void CreateDefaultOnDisk(const TEString &path);

    Entity CreateEntity(const TEString &name = "Entity");
    Entity CreateEntityWithID(EntityID id, const TEString &name = "Entity");
    void DestroyEntity(Entity entity);
    void SetParent(Entity child, Entity parent);
    void ReorderChild(Entity parent, Entity child, size_t newIndex);
    void ReorderEntity(Entity entityToMove, Entity targetEntity, bool insertAfter);

    void OnRuntimeStart();
    void OnRuntimeStop();
    void OnUpdateRuntime(float dt);
    void OnUpdateEditor(float dt);
    void ExtractRenderFrame(uint32_t viewportWidth, uint32_t viewportHeight);
    void OnRenderRuntime(class Renderer2D *renderer, uint32_t viewportWidth, uint32_t viewportHeight);

    bool IsRuntimeRunning() const { return m_IsRuntimeRunning; }

    static TERef<Scene> Copy(TERef<Scene> other);

    EntityManager &GetEntityManager() { return m_EntityManager; }
    TERef<PhysicsWorld> GetPhysicsWorld() const { return m_PhysicsWorld; }

    void SetNetworkManager(TERef<NetworkManager> netMgr) { m_NetworkManager = netMgr; }
    TERef<NetworkManager> GetNetworkManager() const { return m_NetworkManager; }

    static class ComponentRegistry &GetGlobalComponentRegistry();

    const TEString &GetEmbeddedScriptSource() const { return m_EmbeddedScriptSource; }
    void SetEmbeddedScriptSource(const TEString &source)
    {
        m_EmbeddedScriptSource = source;
        MarkDirty(true);
    }
    bool HasEmbeddedScript() const { return !m_EmbeddedScriptSource.IsEmpty(); }
    SystemScheduler &GetSystemScheduler() { return m_SystemScheduler; }
    const SystemScheduler &GetSystemScheduler() const { return m_SystemScheduler; }
    RenderWorld &GetRenderWorld() { return m_RenderWorld; }
    const RenderWorld &GetRenderWorld() const { return m_RenderWorld; }

private:
    EntityManager m_EntityManager;
    SystemScheduler m_SystemScheduler;
    RenderWorld m_RenderWorld;
    TEMatrix4 m_ExtractedViewProjection = TEMatrix4(1.0f);
    bool m_HasExtractedFrame = false;
    TERef<PhysicsWorld> m_PhysicsWorld;
    TERef<NetworkManager> m_NetworkManager;
    TEScope<TScriptInstance> m_SceneScriptInstance;
    Ticker m_FixedTicker;
    AssetHandle m_Handle = NullAssetHandle;
    TEString m_Name;
    TEString m_AssetPath;
    bool m_IsDirty = false;
    bool m_IsRuntimeRunning = false;
    TEString m_EmbeddedScriptSource;
};

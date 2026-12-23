#pragma once
#include "Asset.hpp"
#include "EntityManager.hpp"

#include "Time/Ticker.hpp"
#include "TScriptInstance.hpp"

class PhysicsWorld;
class NetworkManager;

TE_CLASS()
class TE_API Scene : public Asset, public TEEnableSharedFromThis<Scene>
{
public:
    GENERATED_BODY(Scene)

    Scene();
    Scene(const TEString &name);
    ~Scene() = default;
    Scene(const Scene &) = delete;
    Scene &operator=(const Scene &) = delete;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    virtual const TEString &GetType() const override
    {
        static TEString type = "Scene";
        return type;
    }
    virtual const TEString &GetName() const override { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString desc;
        desc = "TimeEngine Scene: " + m_Name;
        return desc;
    }

    // Asset Metadata Overrides
    virtual TEString GetDefaultExtension() const override { return ".tescene"; }
    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/Core/SceneIcon.png"; }

    // ISavable Overrides
    virtual TEString GetSavableID() const override { return "ActiveScene"; }
    virtual TEString GetSavableDisplayName() const override { return m_Name.empty() ? "Untitled Scene" : m_Name; }
    virtual TEString GetSavableType() const override { return "Scene"; }
    virtual TEString GetSavablePath() const override { return GetAssetPath(); }
    virtual void MarkDirty(bool dirty = true) override;
    virtual bool Save() override;

    virtual void OnContentBrowserCreate(const TEString &path) override;

    Entity CreateEntity(const TEString &name = "Entity");
    Entity CreateEntityWithID(EntityID id, const TEString &name = "Entity");
    void DestroyEntity(Entity entity);
    void SetParent(Entity child, Entity parent);
    void ReorderChild(Entity parent, Entity child, size_t newIndex);
    void ReorderEntity(Entity entityToMove, Entity targetEntity, bool insertAfter);

    void OnRuntimeStart();
    void OnRuntimeStop();
    void OnUpdateRuntime(float dt);
    void OnRenderRuntime(class Renderer2D *renderer, uint32_t viewportWidth, uint32_t viewportHeight);

    bool IsRuntimeRunning() const { return m_IsRuntimeRunning; }

    static TERef<Scene> Copy(TERef<Scene> other);

    EntityManager &GetEntityManager() { return m_EntityManager; }
    TERef<PhysicsWorld> GetPhysicsWorld() const { return m_PhysicsWorld; }

    void SetNetworkManager(TERef<NetworkManager> netMgr) { m_NetworkManager = netMgr; }
    TERef<NetworkManager> GetNetworkManager() const { return m_NetworkManager; }

    static class ComponentRegistry &GetGlobalComponentRegistry();

    // Embedded Scene Script (Dual View: Code + Graph along Viewport)
    const TEString &GetEmbeddedScriptSource() const { return m_EmbeddedScriptSource; }
    void SetEmbeddedScriptSource(const TEString &source)
    {
        m_EmbeddedScriptSource = source;
        MarkDirty(true);
    }
    bool HasEmbeddedScript() const { return !m_EmbeddedScriptSource.IsEmpty(); }

private:
    EntityManager m_EntityManager;
    TERef<PhysicsWorld> m_PhysicsWorld;
    TERef<NetworkManager> m_NetworkManager;
    TEScope<TScriptInstance> m_SceneScriptInstance;
    Ticker m_FixedTicker;
    AssetHandle m_Handle;
    TEString m_Name;
    bool m_IsRuntimeRunning = false;
    TEString m_EmbeddedScriptSource;
};

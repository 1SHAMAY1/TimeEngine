#pragma once
#include "Asset.hpp"
#include "AssetComponentContainer.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"

TE_CLASS()
class TE_API GameManagerAsset : public Asset
{
public:
    GENERATED_BODY(GameManagerAsset)

    GameManagerAsset() = default;
    virtual ~GameManagerAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "GameManager";
        return s_Type;
    }

    virtual const TEString &GetName() const override { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc =
            "Game Manager Asset: Defines gameplay rules, player spawning, and controller bindings.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tegamemanager"; }

    virtual TERef<Asset> Clone() const override
    {
        auto clone = CreateRef<GameManagerAsset>();
        clone->m_Name = m_Name;
        clone->m_PlayerAssetPath = m_PlayerAssetPath;
        clone->m_ControllerAssetPath = m_ControllerAssetPath;
        clone->m_bAutoSpawnPlayer = m_bAutoSpawnPlayer;
        clone->m_DefaultTimeScale = m_DefaultTimeScale;
        clone->m_SourceText = m_SourceText;
        if (m_Components.IsInitialized())
            clone->m_Components.DeserializeFromText(m_Components.SerializeToText());
        return clone;
    }

    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    const TEString &GetPlayerAssetPath() const { return m_PlayerAssetPath; }
    void SetPlayerAssetPath(const TEString &path) { m_PlayerAssetPath = path; }

    const TEString &GetControllerAssetPath() const { return m_ControllerAssetPath; }
    void SetControllerAssetPath(const TEString &path) { m_ControllerAssetPath = path; }

    bool GetAutoSpawnPlayer() const { return m_bAutoSpawnPlayer; }
    void SetAutoSpawnPlayer(bool autoSpawn) { m_bAutoSpawnPlayer = autoSpawn; }

    float GetDefaultTimeScale() const { return m_DefaultTimeScale; }
    void SetDefaultTimeScale(float scale) { m_DefaultTimeScale = scale; }

    const TEString &GetSourceText() const { return m_SourceText; }
    void SetSourceText(const TEString &text) { m_SourceText = text; }

    AssetComponentContainer &GetComponents() { return m_Components; }
    const AssetComponentContainer &GetComponents() const { return m_Components; }

    TE_PROPERTY(DisplayName = "Player", Category = "Asset:Player")
    TEString m_PlayerAssetPath = "";

    TE_PROPERTY(DisplayName = "Controller", Category = "Asset:PlayerController")
    TEString m_ControllerAssetPath = "";

    TE_PROPERTY(DisplayName = "Auto Spawn Player")
    bool m_bAutoSpawnPlayer = true;

    TE_PROPERTY(DisplayName = "Time Scale")
    float m_DefaultTimeScale = 1.0f;

private:
    AssetComponentContainer m_Components;
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewGameManager";
    TEString m_SourceText = "// GameManager - TScript\n"
                            "// Variables are declared in the Variables panel (Bottom-Left).\n"
                            "// ECS components are managed in the ECS Hierarchy (Top-Left).\n\n"
                            "on_ready() {\n"
                            "    Score = 0;\n"
                            "}\n\n"
                            "on_update(dt) {\n"
                            "    if (MatchDuration > 0.0) {\n"
                            "        MatchDuration = MatchDuration - dt;\n"
                            "    }\n"
                            "}\n";
};

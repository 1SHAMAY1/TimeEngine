#pragma once
#include "PreRequisites.h"
#include "AssetComponentContainer.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"

TE_CLASS()
class TE_API GameManagerAsset
{
public:
    GENERATED_BODY(GameManagerAsset)

    GameManagerAsset() = default;
    virtual ~GameManagerAsset() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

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

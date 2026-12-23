#pragma once
#include "Asset.hpp"
#include "AssetComponentContainer.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"

TE_CLASS()
class TE_API PlayerControllerAsset : public Asset
{
public:
    GENERATED_BODY(PlayerControllerAsset)

    PlayerControllerAsset() = default;
    virtual ~PlayerControllerAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "PlayerController";
        return s_Type;
    }

    virtual const TEString &GetName() const override { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc =
            "Player Controller Asset: Defines input routing and action evaluation via InputMappingContext.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".tecontroller"; }

    virtual TERef<Asset> Clone() const override
    {
        auto clone = CreateRef<PlayerControllerAsset>();
        clone->m_Name = m_Name;
        clone->m_MappingContextPath = m_MappingContextPath;
        clone->m_bEnableLookAtCursor = m_bEnableLookAtCursor;
        clone->m_Deadzone = m_Deadzone;
        clone->m_SourceText = m_SourceText;
        if (m_Components.IsInitialized())
            clone->m_Components.DeserializeFromText(m_Components.SerializeToText());
        return clone;
    }

    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    const TEString &GetMappingContextPath() const { return m_MappingContextPath; }
    void SetMappingContextPath(const TEString &path) { m_MappingContextPath = path; }

    bool GetEnableLookAtCursor() const { return m_bEnableLookAtCursor; }
    void SetEnableLookAtCursor(bool enable) { m_bEnableLookAtCursor = enable; }

    float GetDeadzone() const { return m_Deadzone; }
    void SetDeadzone(float deadzone) { m_Deadzone = deadzone; }

    const TEString &GetSourceText() const { return m_SourceText; }
    void SetSourceText(const TEString &text) { m_SourceText = text; }

    AssetComponentContainer &GetComponents() { return m_Components; }
    const AssetComponentContainer &GetComponents() const { return m_Components; }

    TE_PROPERTY(DisplayName = "Input Mapping Context", Category = "Asset:InputMappingContext")
    TEString m_MappingContextPath = "";

    TE_PROPERTY(DisplayName = "Look At Cursor")
    bool m_bEnableLookAtCursor = false;

    TE_PROPERTY(DisplayName = "Deadzone")
    float m_Deadzone = 0.15f;

private:
    AssetComponentContainer m_Components;
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewPlayerController";
    TEString m_SourceText = "// PlayerController - TScript\n"
                            "// Variables are declared in the Variables panel (Bottom-Left).\n"
                            "// ECS components are managed in the ECS Hierarchy (Top-Left).\n\n"
                            "on_ready() {\n"
                            "    InputEnabled = true;\n"
                            "}\n\n"
                            "on_action(string actionName) {\n"
                            "    if (actionName == \"Jump\") {\n"
                            "        TE_CORE_INFO(\"Jump action triggered\");\n"
                            "    }\n"
                            "}\n";
};

#pragma once
#include "PreRequisites.h"
#include "Editor/History/IEditorCommand.hpp"
#include "AssetEditorRegistry.hpp"

template <typename T> class ChangeAssetTextureCommand : public IEditorCommand
{
public:
    ChangeAssetTextureCommand(TERef<T> asset, AssetHandle oldHandle, AssetHandle newHandle,
                              const TEString &assetPath = "")
        : m_Asset(asset), m_OldHandle(oldHandle), m_NewHandle(newHandle), m_AssetPath(assetPath)
    {
    }

    void Execute() override
    {
        if (m_Asset)
        {
            m_Asset->SetTextureHandle(m_NewHandle);
            if (!m_AssetPath.empty())
                AssetEditorRegistry::MarkAssetDirty(m_AssetPath, true);
        }
    }

    void Undo() override
    {
        if (m_Asset)
        {
            m_Asset->SetTextureHandle(m_OldHandle);
            if (!m_AssetPath.empty())
                AssetEditorRegistry::MarkAssetDirty(m_AssetPath, true);
        }
    }

    TEString GetDescription() const override
    {
        return "Change " + (m_Asset ? m_Asset->GetName() : TEString("Asset")) + " Texture";
    }

    bool CanMergeWith(const IEditorCommand *other) const override
    {
        const auto *otherCmd = DynamicCast<const ChangeAssetTextureCommand<T> *>(other);
        return otherCmd && otherCmd->m_Asset == m_Asset;
    }

    void MergeWith(const IEditorCommand *other) override
    {
        const auto *otherCmd = DynamicCast<const ChangeAssetTextureCommand<T> *>(other);
        if (otherCmd)
            m_NewHandle = otherCmd->m_NewHandle;
    }

private:
    TERef<T> m_Asset;
    AssetHandle m_OldHandle = 0;
    AssetHandle m_NewHandle = 0;
    TEString m_AssetPath;
};

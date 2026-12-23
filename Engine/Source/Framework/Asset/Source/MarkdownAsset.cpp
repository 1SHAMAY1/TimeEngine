#include "PreRequisites.h"
#include "MarkdownAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(MarkdownAsset);

MarkdownAsset::MarkdownAsset() { m_Handle = AssetRegistry::RegisterPath(""); }

MarkdownAsset::MarkdownAsset(const TEString &name) : m_Name(name) { m_Handle = AssetRegistry::RegisterPath(""); }

TERef<Asset> MarkdownAsset::Clone() const
{
    auto clone = CreateRef<MarkdownAsset>(m_Name);
    clone->m_Content = m_Content;
    clone->m_AssetPath = m_AssetPath;
    return clone;
}

bool MarkdownAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("MarkdownAsset: File not found at path: {0}", path.c_str());
        return false;
    }

    m_AssetPath = path;
    m_Name = path.GetStem();
    m_Handle = AssetRegistry::RegisterPath(path);
    m_Content = TEFileSystem::ReadAllText(path);

    TE_CORE_INFO("MarkdownAsset: Successfully loaded '{0}' ({1} characters)", path.c_str(), m_Content.length());
    return true;
}

bool MarkdownAsset::SaveToFile(const TEString &path)
{
    if (path.empty())
    {
        TE_CORE_ERROR("MarkdownAsset::SaveToFile: Path cannot be empty!");
        return false;
    }

    m_AssetPath = path;
    m_Name = path.GetStem();
    return TEFileSystem::WriteAllText(path, m_Content);
}

void MarkdownAsset::OnContentBrowserCreate(const TEString &path)
{
    m_AssetPath = path;
    m_Name = path.GetStem();
    m_Content = "# " + m_Name +
                "\n\n"
                "> [!NOTE]\n"
                "> Created documentation asset in TimeEngine.\n\n"
                "## Overview\n\n"
                "- [ ] Write introduction\n"
                "- [ ] Add flowchart diagram\n\n"
                "```flowchart\n"
                "Start -> ProcessData -> [Decision] -> Done\n"
                "```\n";

    SaveToFile(path);
}

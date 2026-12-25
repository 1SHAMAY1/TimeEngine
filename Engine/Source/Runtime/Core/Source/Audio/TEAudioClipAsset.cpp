#include "PreRequisites.h"
#include "Audio/TEAudioClipAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(TEAudioClipAsset);

TEAudioClipAsset::TEAudioClipAsset() { m_Handle = 0; }

TEAudioClipAsset::TEAudioClipAsset(const TEString &filePath) : m_SourceFilePath(filePath) { LoadFromFile(filePath); }

TEAudioClipAsset::~TEAudioClipAsset()
{
    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::UnloadClip(m_ClipHandle);
        m_ClipHandle = InvalidAudioClip;
    }
}

TERef<Asset> TEAudioClipAsset::Clone() const
{
    auto copy = CreateRef<TEAudioClipAsset>();
    copy->m_Name = m_Name;
    copy->m_SourceFilePath = m_SourceFilePath;
    copy->m_Duration = m_Duration;
    copy->m_SampleRate = m_SampleRate;
    copy->m_Channels = m_Channels;
    return copy;
}

bool TEAudioClipAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("TEAudioClipAsset: Failed to open file: {0}", path);
        return false;
    }

    m_Handle = AssetRegistry::RegisterPath(path);

    if (path.EndsWith(".teasset", ESearchCase::IgnoreCase))
    {
        TEString sourcePath;
        TEFileSystem::ForEachLine(path,
                                  [this, &sourcePath](const TEString &line)
                                  {
                                      if (line.StartsWith("Name: "))
                                          m_Name = line.Mid(6).Trim();
                                      else if (line.StartsWith("Source: "))
                                          sourcePath = line.Mid(8).Trim();
                                      return true;
                                  });

        if (!sourcePath.IsEmpty())
        {
            m_SourceFilePath = sourcePath;
            if (m_ClipHandle != InvalidAudioClip)
            {
                AudioEngine::UnloadClip(m_ClipHandle);
            }
            m_ClipHandle = AudioEngine::LoadClip(sourcePath);
            return m_ClipHandle != InvalidAudioClip;
        }
    }
    else
    {
        m_SourceFilePath = path;
        m_Name = path.GetStem();
        if (m_ClipHandle != InvalidAudioClip)
        {
            AudioEngine::UnloadClip(m_ClipHandle);
        }
        m_ClipHandle = AudioEngine::LoadClip(path);
        return m_ClipHandle != InvalidAudioClip;
    }
    return false;
}

bool TEAudioClipAsset::SaveToFile(const TEString &path)
{
    TEString content = "Type: TEAudioClip\n";
    content += "Name: " + m_Name + "\n";
    content += "Source: " + m_SourceFilePath + "\n";
    return TEFileSystem::WriteAllText(path, content);
}

void TEAudioClipAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}

bool TEAudioClipAsset::ImportFromSource(const TEString &sourceFilePath, const AssetImportConfig &config,
                                        const TEString &destinationAssetPath)
{
    m_Name = destinationAssetPath.GetStem();
    m_SourceFilePath = sourceFilePath;
    m_ClipHandle = AudioEngine::LoadClip(sourceFilePath);
    if (m_ClipHandle == InvalidAudioClip)
    {
        TE_CORE_ERROR("TEAudioClipAsset::ImportFromSource - Failed to load audio from {0}", sourceFilePath);
        return false;
    }
    return SaveToFile(destinationAssetPath);
}

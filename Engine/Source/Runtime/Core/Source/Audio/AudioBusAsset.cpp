#include "PreRequisites.h"
#include "Audio/AudioBusAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(AudioBusAsset);

bool AudioBusAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    m_AssetPath = path;
    m_Handle = AssetRegistry::RegisterPath(path);
    m_Name = path.GetStem();

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  if (line.StartsWith("BusName: "))
                                      BusName = line.Mid(9).Trim();
                                  else if (line.StartsWith("ParentBusName: "))
                                      ParentBusName = line.Mid(15).Trim();
                                  else if (line.StartsWith("ParentBusPath: "))
                                      ParentBusPath = line.Mid(15).Trim();
                                  else if (line.StartsWith("Volume: "))
                                      Volume = line.Mid(8).Trim().ToFloat();
                                  else if (line.StartsWith("Pitch: "))
                                      Pitch = line.Mid(7).Trim().ToFloat();
                                  else if (line.StartsWith("Muted: "))
                                      bMuted = (line.Mid(7).Trim() == "true");
                                  else if (line.StartsWith("Solo: "))
                                      bSolo = (line.Mid(6).Trim() == "true");
                                  else if (line.StartsWith("MaxConcurrentVoices: "))
                                      MaxConcurrentVoices = line.Mid(21).Trim().ToInt();
                                  else if (line.StartsWith("DuckingTargetBus: "))
                                      DuckingTargetBus = line.Mid(18).Trim();
                                  else if (line.StartsWith("DuckingAmount: "))
                                      DuckingAmount = line.Mid(15).Trim().ToFloat();
                                  return true;
                              });

    return true;
}

bool AudioBusAsset::SaveToFile(const TEString &path)
{
    TEString content = "AudioBusAsset: " + m_Name + "\n";
    content += "BusName: " + BusName + "\n";
    content += "ParentBusName: " + ParentBusName + "\n";
    content += "ParentBusPath: " + ParentBusPath + "\n";
    content += "Volume: " + TEString::FromFloat(Volume) + "\n";
    content += "Pitch: " + TEString::FromFloat(Pitch) + "\n";
    content += "Muted: " + TEString(bMuted ? "true" : "false") + "\n";
    content += "Solo: " + TEString(bSolo ? "true" : "false") + "\n";
    content += "MaxConcurrentVoices: " + TEString::FromInt(MaxConcurrentVoices) + "\n";
    content += "DuckingTargetBus: " + DuckingTargetBus + "\n";
    content += "DuckingAmount: " + TEString::FromFloat(DuckingAmount) + "\n";

    m_AssetPath = path;
    return TEFileSystem::WriteAllText(path, content);
}

void AudioBusAsset::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewAudioBus";
    TEString finalPath = path / (baseName + ".teaudiobus");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teaudiobus");

    auto bus = CreateRef<AudioBusAsset>();
    bus->SetName(finalPath.GetStem());
    bus->BusName = finalPath.GetStem();
    bus->SaveToFile(finalPath);
}

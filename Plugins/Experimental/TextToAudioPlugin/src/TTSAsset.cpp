#include "TTSAsset.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(TTSAsset);

TEString TTSAsset::SerializeToText() const
{
    TEString out;
    out += "TTSAsset: " + m_Name + "\n";
    out += "Text: " + Text + "\n";
    out += "Volume: " + TEString::FromFloat(Volume) + "\n";
    out += "Pitch: " + TEString::FromFloat(Pitch) + "\n";
    out += "Rate: " + TEString::FromFloat(Rate) + "\n";
    out += "EnableAcoustics: " + TEString(EnableAcoustics ? "true" : "false") + "\n";
    return out;
}

bool TTSAsset::SaveToFile(const TEString &path)
{
    m_AssetPath = path;
    return TEFileSystem::WriteAllText(path, SerializeToText());
}

bool TTSAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("TTSAsset::LoadFromFile: File does not exist: {0}", path.c_str());
        return false;
    }

    m_AssetPath = path;
    TEFileSystem::ForEachLine(path,
                              [&](const TEString &rawLine)
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;

                                  if (line.StartsWith("TTSAsset:"))
                                      m_Name = line.Substr(9).Trim();
                                  else if (line.StartsWith("Text:"))
                                      Text = line.Substr(5).Trim();
                                  else if (line.StartsWith("Volume:"))
                                      Volume = line.Substr(7).Trim().ToFloat();
                                  else if (line.StartsWith("Pitch:"))
                                      Pitch = line.Substr(6).Trim().ToFloat();
                                  else if (line.StartsWith("Rate:"))
                                      Rate = line.Substr(5).Trim().ToFloat();
                                  else if (line.StartsWith("EnableAcoustics:"))
                                      EnableAcoustics = line.Substr(16).Trim().Equals("true", ESearchCase::IgnoreCase);

                                  return true;
                              });
    return true;
}

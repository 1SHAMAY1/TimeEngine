#include "PreRequisites.h"
#include "TopDownGameManagerAsset.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TopDownGameManagerAsset::TopDownGameManagerAsset()
{
    SetName("TopDownGameManager");
    SetPlayerAssetPath("TopDownPlayer");
    SetControllerAssetPath("TopDownPlayerController");
    m_ArenaSize = {1100.0f, 600.0f};
}

TERef<Asset> TopDownGameManagerAsset::Clone() const
{
    auto clone = CreateRef<TopDownGameManagerAsset>();
    clone->SetName(GetName());
    clone->SetPlayerAssetPath(GetPlayerAssetPath());
    clone->SetControllerAssetPath(GetControllerAssetPath());
    clone->SetSourceText(GetSourceText());
    clone->m_ArenaSize = m_ArenaSize;
    return clone;
}

bool TopDownGameManagerAsset::LoadFromFile(const TEString &path)
{
    if (!GameManagerAsset::LoadFromFile(path))
        return false;

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  if (line.StartsWith("ArenaSize: "))
                                  {
                                      auto parts = line.Mid(11).Trim().Split(' ');
                                      if (parts.Num() >= 2)
                                      {
                                          m_ArenaSize.x = parts[0].ToFloat();
                                          m_ArenaSize.y = parts[1].ToFloat();
                                      }
                                  }
                                  return true;
                              });

    return true;
}

bool TopDownGameManagerAsset::SaveToFile(const TEString &path)
{
    TEString content = "TopDownGameManagerAsset: " + GetName() + "\n";
    content += "PlayerAsset: " + GetPlayerAssetPath() + "\n";
    content += "ControllerAsset: " + GetControllerAssetPath() + "\n";
    content += "ArenaSize: " + TEString::FromFloat(m_ArenaSize.x) + " " + TEString::FromFloat(m_ArenaSize.y) + "\n";
    content += "---BeginTScript---\n";
    content += GetSourceText();
    if (!GetSourceText().EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n";

    SetAssetPath(path);
    return TEFileSystem::WriteAllText(path, content);
}

void TopDownGameManagerAsset::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewTopDownGameManager";
    TEString finalPath = path / (baseName + ".tetopdowngamemanager");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tetopdowngamemanager");
    }

    auto gm = CreateRef<TopDownGameManagerAsset>();
    gm->SetName(finalPath.GetStem());
    gm->SaveToFile(finalPath);
}

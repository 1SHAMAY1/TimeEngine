#include "PreRequisites.h"
#include "GameManagerAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool GameManagerAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    m_Name = path.GetStem();

    bool inSource = false;
    bool inECS = false;
    TEString sourceBuffer = "";
    TEString ecsBuffer = "";

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  if (inSource)
                                  {
                                      if (line == "---EndTScript---")
                                      {
                                          inSource = false;
                                          m_SourceText = sourceBuffer;
                                      }
                                      else
                                      {
                                          sourceBuffer += line + "\n";
                                      }
                                      return true;
                                  }
                                  if (inECS)
                                  {
                                      if (line == "---EndECS---")
                                      {
                                          inECS = false;
                                      }
                                      else
                                      {
                                          ecsBuffer += line + "\n";
                                      }
                                      return true;
                                  }

                                  if (line.StartsWith("PlayerAsset: "))
                                  {
                                      m_PlayerAssetPath = line.Mid(13).Trim();
                                  }
                                  else if (line.StartsWith("ControllerAsset: "))
                                  {
                                      m_ControllerAssetPath = line.Mid(17).Trim();
                                  }
                                  else if (line.StartsWith("AutoSpawnPlayer: "))
                                  {
                                      m_bAutoSpawnPlayer = (line.Mid(17).Trim() == "true");
                                  }
                                  else if (line.StartsWith("DefaultTimeScale: "))
                                  {
                                      m_DefaultTimeScale = line.Mid(18).Trim().ToFloat();
                                  }
                                  else if (line == "---BeginTScript---")
                                  {
                                      inSource = true;
                                      sourceBuffer = "";
                                  }
                                  else if (line == "---BeginECS---")
                                  {
                                      inECS = true;
                                      ecsBuffer = "";
                                  }
                                  return true;
                              });

    m_Components.Clear();
    if (!ecsBuffer.IsEmpty())
        m_Components.DeserializeFromText(ecsBuffer);

    return true;
}

bool GameManagerAsset::SaveToFile(const TEString &path)
{
    TEString content = "GameManagerAsset: " + m_Name + "\n";
    content += "PlayerAsset: " + m_PlayerAssetPath + "\n";
    content += "ControllerAsset: " + m_ControllerAssetPath + "\n";
    content += "AutoSpawnPlayer: " + TEString(m_bAutoSpawnPlayer ? "true" : "false") + "\n";
    content += "DefaultTimeScale: " + TEString::FromFloat(m_DefaultTimeScale) + "\n";
    content += "---BeginTScript---\n";
    content += m_SourceText;
    if (!m_SourceText.EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n";

    if (m_Components.IsInitialized())
    {
        TEString ecsText = m_Components.SerializeToText();
        if (!ecsText.IsEmpty())
            content += "---BeginECS---\n" + ecsText + "---EndECS---\n";
    }

    return TEFileSystem::WriteAllText(path, content);
}

void GameManagerAsset::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewGameManager";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto gm = CreateRef<GameManagerAsset>();
    gm->SetName(finalPath.GetStem());
    gm->SaveToFile(finalPath);
}

static AssetTypeDescriptor MakeGameManagerAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "GameManager";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<GameManagerAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/GameManagerIcon.png";
    desc.DefaultHoverDescription =
        "Game Manager Asset: Defines gameplay rules, player spawning, and controller bindings.";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<GameManagerAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<GameManagerAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<GameManagerAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<GameManagerAsset>(src);
        if (!srcAsset)
            return false;
        auto clone = CreateRef<GameManagerAsset>();
        clone->SetName(srcAsset->GetName());
        clone->SetPlayerAssetPath(srcAsset->GetPlayerAssetPath());
        clone->SetControllerAssetPath(srcAsset->GetControllerAssetPath());
        clone->SetAutoSpawnPlayer(srcAsset->GetAutoSpawnPlayer());
        clone->SetDefaultTimeScale(srcAsset->GetDefaultTimeScale());
        clone->SetSourceText(srcAsset->GetSourceText());
        if (srcAsset->GetComponents().IsInitialized())
            clone->GetComponents().DeserializeFromText(srcAsset->GetComponents().SerializeToText());
        w.SetPayloadRef<GameManagerAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<GameManagerAsset>();
        asset->SetName(name.IsEmpty() ? "NewGameManager" : name);
        w.SetPayloadRef<GameManagerAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        GameManagerAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(GameManager, MakeGameManagerAssetDescriptor())

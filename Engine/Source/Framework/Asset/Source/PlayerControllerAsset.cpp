#include "PreRequisites.h"
#include "PlayerControllerAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool PlayerControllerAsset::LoadFromFile(const TEString &path)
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

                                  if (line.StartsWith("MappingContextPath: "))
                                  {
                                      m_MappingContextPath = line.Mid(20).Trim();
                                  }
                                  else if (line.StartsWith("EnableLookAtCursor: "))
                                  {
                                      m_bEnableLookAtCursor = (line.Mid(20).Trim() == "true");
                                  }
                                  else if (line.StartsWith("Deadzone: "))
                                  {
                                      m_Deadzone = line.Mid(10).Trim().ToFloat();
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

bool PlayerControllerAsset::SaveToFile(const TEString &path)
{
    TEString content = "PlayerControllerAsset: " + m_Name + "\n";
    content += "MappingContextPath: " + m_MappingContextPath + "\n";
    content += "EnableLookAtCursor: " + TEString(m_bEnableLookAtCursor ? "true" : "false") + "\n";
    content += "Deadzone: " + TEString::FromFloat(m_Deadzone) + "\n";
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

void PlayerControllerAsset::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewPlayerController";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto pc = CreateRef<PlayerControllerAsset>();
    pc->SetName(finalPath.GetStem());
    pc->SaveToFile(finalPath);
}

static AssetTypeDescriptor MakePlayerControllerAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "PlayerController";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<PlayerControllerAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/PlayerControllerIcon.png";
    desc.DefaultHoverDescription =
        "Player Controller Asset: Defines input routing and action evaluation via InputMappingContext.";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<PlayerControllerAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<PlayerControllerAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<PlayerControllerAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<PlayerControllerAsset>(src);
        if (!srcAsset)
            return false;
        auto clone = CreateRef<PlayerControllerAsset>();
        clone->SetName(srcAsset->GetName());
        clone->SetMappingContextPath(srcAsset->GetMappingContextPath());
        clone->SetEnableLookAtCursor(srcAsset->GetEnableLookAtCursor());
        clone->SetDeadzone(srcAsset->GetDeadzone());
        clone->SetSourceText(srcAsset->GetSourceText());
        if (srcAsset->GetComponents().IsInitialized())
            clone->GetComponents().DeserializeFromText(srcAsset->GetComponents().SerializeToText());
        w.SetPayloadRef<PlayerControllerAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<PlayerControllerAsset>();
        asset->SetName(name.IsEmpty() ? "NewPlayerController" : name);
        w.SetPayloadRef<PlayerControllerAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        PlayerControllerAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(PlayerController, MakePlayerControllerAssetDescriptor())

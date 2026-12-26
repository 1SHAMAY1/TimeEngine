#include "PreRequisites.h"
#include "PlayerAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "CapsuleColliderComponent.hpp"
#include "Log.h"
#include "PlayerMovementComponent2D.hpp"
#include "SpriteComponent.hpp"
#include "Utils/TEFileSystem.hpp"

PlayerAsset::PlayerAsset() { EnsureDefaultComponents(); }

void PlayerAsset::EnsureDefaultComponents()
{
    m_Components.EnsureInitialized("Root");
    EntityManager *em = m_Components.GetEntityManager();
    EntityID rootId = m_Components.GetRootID();
    if (!em || rootId == 0)
        return;

    if (!em->HasComponent<PlayerMovementComponent2D>(rootId))
        em->AddComponent<PlayerMovementComponent2D>(rootId);
    if (!em->HasComponent<CapsuleColliderComponent>(rootId))
        em->AddComponent<CapsuleColliderComponent>(rootId);
    if (!em->HasComponent<SpriteComponent>(rootId))
        em->AddComponent<SpriteComponent>(rootId);
}

bool PlayerAsset::LoadFromFile(const TEString &path)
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

                                  if (line.StartsWith("SpritePath: "))
                                  {
                                      m_SpritePath = line.Mid(12).Trim();
                                  }
                                  else if (line.StartsWith("MovementMode: "))
                                  {
                                      TEString modeStr = line.Mid(14).Trim();
                                      if (modeStr == "SideScroller" || modeStr == "Walking")
                                          modeStr = "Walk";
                                      else if (modeStr == "Falling")
                                          modeStr = "Fall";
                                      m_DefaultMovementMode = modeStr.IsEmpty() ? "Walk" : modeStr;
                                  }
                                  else if (line.StartsWith("MaxSpeed: "))
                                  {
                                      m_MaxSpeed = line.Mid(10).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("Acceleration: "))
                                  {
                                      m_Acceleration = line.Mid(14).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("Friction: "))
                                  {
                                      m_Friction = line.Mid(10).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("JumpForce: "))
                                  {
                                      m_JumpForce = line.Mid(11).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("ColliderSize: "))
                                  {
                                      auto parts = line.Mid(14).Trim().Split(' ');
                                      if (parts.Num() >= 2)
                                      {
                                          m_ColliderSize.x = parts[0].ToFloat();
                                          m_ColliderSize.y = parts[1].ToFloat();
                                      }
                                  }
                                  else if (line.StartsWith("AnimStateMachinePath: "))
                                  {
                                      m_AnimStateMachinePath = line.Mid(22).Trim();
                                  }
                                  else if (line.StartsWith("DefaultControllerPath: "))
                                  {
                                      m_DefaultControllerPath = line.Mid(23).Trim();
                                  }
                                  else if (line.StartsWith("PlayerTag: "))
                                  {
                                      m_PlayerTag = line.Mid(11).Trim();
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
    else
        EnsureDefaultComponents();

    return true;
}

bool PlayerAsset::SaveToFile(const TEString &path)
{
    TEString content = "---BeginTScript---\n";
    content += m_SourceText;
    if (!m_SourceText.EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n\n";

    content += "---BeginMetadata---\n";
    content += "PlayerAsset: " + m_Name + "\n";
    content += "SpritePath: " + m_SpritePath + "\n";
    content += "MovementMode: " + m_DefaultMovementMode + "\n";
    content += "MaxSpeed: " + TEString::FromFloat(m_MaxSpeed) + "\n";
    content += "Acceleration: " + TEString::FromFloat(m_Acceleration) + "\n";
    content += "Friction: " + TEString::FromFloat(m_Friction) + "\n";
    content += "JumpForce: " + TEString::FromFloat(m_JumpForce) + "\n";
    content +=
        "ColliderSize: " + TEString::FromFloat(m_ColliderSize.x) + " " + TEString::FromFloat(m_ColliderSize.y) + "\n";
    content += "PlayerTag: " + m_PlayerTag + "\n";
    content += "AnimStateMachinePath: " + m_AnimStateMachinePath + "\n";
    content += "DefaultControllerPath: " + m_DefaultControllerPath + "\n";
    content += "---EndMetadata---\n";

    if (m_Components.IsInitialized())
    {
        TEString ecsText = m_Components.SerializeToText();
        if (!ecsText.IsEmpty())
            content += "---BeginECS---\n" + ecsText + "---EndECS---\n";
    }

    return TEFileSystem::WriteAllText(path, content);
}

void PlayerAsset::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewPlayer";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto p = CreateRef<PlayerAsset>();
    p->SetName(finalPath.GetStem());
    p->SaveToFile(finalPath);
}

static AssetTypeDescriptor MakePlayerAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Player";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<PlayerAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/PlayerIcon.png";
    desc.DefaultHoverDescription =
        "Player Asset: Defines player appearance, physics attributes, and movement characteristics.";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<PlayerAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<PlayerAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<PlayerAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<PlayerAsset>(src);
        if (!srcAsset)
            return false;
        auto clone = CreateRef<PlayerAsset>();
        clone->SetName(srcAsset->GetName());
        clone->SetSpritePath(srcAsset->GetSpritePath());
        clone->SetDefaultMovementMode(srcAsset->GetDefaultMovementMode());
        clone->SetMaxSpeed(srcAsset->GetMaxSpeed());
        clone->SetAcceleration(srcAsset->GetAcceleration());
        clone->SetFriction(srcAsset->GetFriction());
        clone->SetJumpForce(srcAsset->GetJumpForce());
        clone->SetColliderSize(srcAsset->GetColliderSize());
        clone->SetSourceText(srcAsset->GetSourceText());
        if (srcAsset->GetComponents().IsInitialized())
            clone->GetComponents().DeserializeFromText(srcAsset->GetComponents().SerializeToText());
        w.SetPayloadRef<PlayerAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<PlayerAsset>();
        asset->SetName(name.IsEmpty() ? "NewPlayer" : name);
        w.SetPayloadRef<PlayerAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        PlayerAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Player, MakePlayerAssetDescriptor())

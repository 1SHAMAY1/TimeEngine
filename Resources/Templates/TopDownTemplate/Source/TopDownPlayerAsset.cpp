#include "PreRequisites.h"
#include "TopDownPlayerAsset.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TopDownPlayerAsset::TopDownPlayerAsset()
{
    SetName("TopDownPlayer");
    SetMovementMode(EPlayerAssetMovementMode::TopDown);
    SetMaxSpeed(280.0f);
    SetAcceleration(1200.0f);
    SetFriction(800.0f);
    SetColliderSize({48.0f, 48.0f});
}

TERef<Asset> TopDownPlayerAsset::Clone() const
{
    auto clone = CreateRef<TopDownPlayerAsset>();
    clone->SetName(GetName());
    clone->SetSpritePath(GetSpritePath());
    clone->SetMovementMode(GetMovementMode());
    clone->SetMaxSpeed(GetMaxSpeed());
    clone->SetAcceleration(GetAcceleration());
    clone->SetFriction(GetFriction());
    clone->SetJumpForce(GetJumpForce());
    clone->SetColliderSize(GetColliderSize());
    clone->SetSourceText(GetSourceText());
    clone->m_DashSpeedMultiplier = m_DashSpeedMultiplier;
    clone->m_DashDuration = m_DashDuration;
    clone->m_DashCooldown = m_DashCooldown;
    return clone;
}

bool TopDownPlayerAsset::LoadFromFile(const TEString &path)
{
    if (!PlayerAsset::LoadFromFile(path))
        return false;

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  if (line.StartsWith("DashSpeedMultiplier: "))
                                  {
                                      m_DashSpeedMultiplier = line.Mid(21).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("DashDuration: "))
                                  {
                                      m_DashDuration = line.Mid(14).Trim().ToFloat();
                                  }
                                  else if (line.StartsWith("DashCooldown: "))
                                  {
                                      m_DashCooldown = line.Mid(14).Trim().ToFloat();
                                  }
                                  return true;
                              });

    return true;
}

bool TopDownPlayerAsset::SaveToFile(const TEString &path)
{
    TEString content = "TopDownPlayerAsset: " + GetName() + "\n";
    content += "SpritePath: " + GetSpritePath() + "\n";
    content += "MovementMode: TopDown\n";
    content += "MaxSpeed: " + TEString::FromFloat(GetMaxSpeed()) + "\n";
    content += "Acceleration: " + TEString::FromFloat(GetAcceleration()) + "\n";
    content += "Friction: " + TEString::FromFloat(GetFriction()) + "\n";
    content += "ColliderSize: " + TEString::FromFloat(GetColliderSize().x) + " " + TEString::FromFloat(GetColliderSize().y) + "\n";
    content += "DashSpeedMultiplier: " + TEString::FromFloat(m_DashSpeedMultiplier) + "\n";
    content += "DashDuration: " + TEString::FromFloat(m_DashDuration) + "\n";
    content += "DashCooldown: " + TEString::FromFloat(m_DashCooldown) + "\n";
    content += "---BeginTScript---\n";
    content += GetSourceText();
    if (!GetSourceText().EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n";

    SetAssetPath(path);
    return TEFileSystem::WriteAllText(path, content);
}

void TopDownPlayerAsset::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewTopDownPlayer";
    TEString finalPath = path / (baseName + ".tetopdownplayer");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tetopdownplayer");
    }

    auto p = CreateRef<TopDownPlayerAsset>();
    p->SetName(finalPath.GetStem());
    p->SaveToFile(finalPath);
}

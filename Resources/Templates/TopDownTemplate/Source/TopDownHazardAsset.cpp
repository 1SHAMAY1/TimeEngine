#include "PreRequisites.h"
#include "TopDownHazardAsset.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TopDownHazardAsset::TopDownHazardAsset() : DataAsset("TopDownHazard", "TopDownHazardAsset")
{
    DataAsset::SetFloat("Damage", m_Damage);
    DataAsset::SetFloat("KnockbackImpulse", m_KnockbackImpulse);
    DataAsset::SetFloat("Radius", m_Radius);
    DataAsset::SetFloat("PulseRate", m_PulseRate);
    DataAsset::SetColor("Color", m_Color);
}

TERef<Asset> TopDownHazardAsset::Clone() const
{
    auto clone = CreateRef<TopDownHazardAsset>();
    clone->SetName(GetName());
    clone->SetHandle(GetHandle());
    clone->SetDamage(m_Damage);
    clone->SetKnockbackImpulse(m_KnockbackImpulse);
    clone->SetRadius(m_Radius);
    clone->SetPulseRate(m_PulseRate);
    clone->SetColor(m_Color);
    return clone;
}

bool TopDownHazardAsset::LoadFromFile(const TEString &path)
{
    if (!DataAsset::LoadFromFile(path))
        return false;

    m_Damage = DataAsset::GetFloat("Damage", 20.0f);
    m_KnockbackImpulse = DataAsset::GetFloat("KnockbackImpulse", 450.0f);
    m_Radius = DataAsset::GetFloat("Radius", 45.0f);
    m_PulseRate = DataAsset::GetFloat("PulseRate", 1.8f);
    m_Color = DataAsset::GetColor("Color", TEColor(0.9f, 0.2f, 0.2f, 1.0f));
    return true;
}

bool TopDownHazardAsset::SaveToFile(const TEString &path)
{
    DataAsset::SetFloat("Damage", m_Damage);
    DataAsset::SetFloat("KnockbackImpulse", m_KnockbackImpulse);
    DataAsset::SetFloat("Radius", m_Radius);
    DataAsset::SetFloat("PulseRate", m_PulseRate);
    DataAsset::SetColor("Color", m_Color);
    return DataAsset::SaveToFile(path);
}

void TopDownHazardAsset::OnContentBrowserCreate(const TEString &path)
{
    TEString finalPath = path / "TopDownHazard.tehazard";
    SaveToFile(finalPath);
}

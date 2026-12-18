#include "PreRequisites.h"
#include "TopDownCollectibleAsset.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TopDownCollectibleAsset::TopDownCollectibleAsset() : DataAsset("TopDownCollectible", "TopDownCollectibleAsset")
{
    DataAsset::SetInt("ScoreValue", m_ScoreValue);
    DataAsset::SetFloat("BobbingSpeed", m_BobbingSpeed);
    DataAsset::SetFloat("BobbingHeight", m_BobbingHeight);
    DataAsset::SetFloat("Radius", m_Radius);
    DataAsset::SetColor("Color", m_Color);
}

TERef<Asset> TopDownCollectibleAsset::Clone() const
{
    auto clone = CreateRef<TopDownCollectibleAsset>();
    clone->SetName(GetName());
    clone->SetHandle(GetHandle());
    clone->SetScoreValue(m_ScoreValue);
    clone->SetBobbingSpeed(m_BobbingSpeed);
    clone->SetBobbingHeight(m_BobbingHeight);
    clone->SetRadius(m_Radius);
    clone->SetColor(m_Color);
    return clone;
}

bool TopDownCollectibleAsset::LoadFromFile(const TEString &path)
{
    if (!DataAsset::LoadFromFile(path))
        return false;

    m_ScoreValue = DataAsset::GetInt("ScoreValue", 100);
    m_BobbingSpeed = DataAsset::GetFloat("BobbingSpeed", 3.5f);
    m_BobbingHeight = DataAsset::GetFloat("BobbingHeight", 6.0f);
    m_Radius = DataAsset::GetFloat("Radius", 20.0f);
    m_Color = DataAsset::GetColor("Color", TEColor(0.95f, 0.85f, 0.2f, 1.0f));
    return true;
}

bool TopDownCollectibleAsset::SaveToFile(const TEString &path)
{
    DataAsset::SetInt("ScoreValue", m_ScoreValue);
    DataAsset::SetFloat("BobbingSpeed", m_BobbingSpeed);
    DataAsset::SetFloat("BobbingHeight", m_BobbingHeight);
    DataAsset::SetFloat("Radius", m_Radius);
    DataAsset::SetColor("Color", m_Color);
    return DataAsset::SaveToFile(path);
}

void TopDownCollectibleAsset::OnContentBrowserCreate(const TEString &path)
{
    TEString finalPath = path / "TopDownCollectible.tecollectible";
    SaveToFile(finalPath);
}

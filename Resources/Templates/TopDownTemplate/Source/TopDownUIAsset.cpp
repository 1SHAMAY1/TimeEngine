#include "PreRequisites.h"
#include "TopDownUIAsset.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TopDownUIAsset::TopDownUIAsset() : UIAsset("TopDownHUD")
{
    BuildDefaultHUDLayout();
}

TopDownUIAsset::TopDownUIAsset(const TEString &name) : UIAsset(name)
{
    BuildDefaultHUDLayout();
}

TERef<Asset> TopDownUIAsset::Clone() const
{
    auto clone = CreateRef<TopDownUIAsset>(GetName());
    clone->SetHandle(GetHandle());
    clone->m_HUDPosition = m_HUDPosition;
    clone->m_HUDSize = m_HUDSize;
    clone->m_HealthBarColor = m_HealthBarColor;
    clone->m_StaminaBarColor = m_StaminaBarColor;
    clone->m_BackgroundColor = m_BackgroundColor;
    clone->m_BorderThickness = m_BorderThickness;
    clone->m_ScorePrefix = m_ScorePrefix;
    return clone;
}

bool TopDownUIAsset::LoadFromFile(const TEString &path)
{
    return UIAsset::LoadFromFile(path);
}

bool TopDownUIAsset::SaveToFile(const TEString &path)
{
    return UIAsset::SaveToFile(path);
}

void TopDownUIAsset::OnContentBrowserCreate(const TEString &path)
{
    TEString finalPath = path / "TopDownHUD.tetopdownui";
    SaveToFile(finalPath);
}

void TopDownUIAsset::BuildDefaultHUDLayout()
{
    ClearNodes();

    // 1. Root Screen HUD Container (Top-Left Anchored)
    UIWidgetNodeDef rootPanel;
    rootPanel.Type = "UIBorder";
    rootPanel.ID = "HUD_Root";
    rootPanel.Position = m_HUDPosition;
    rootPanel.Size = m_HUDSize;
    rootPanel.Color = TEVector4(m_BackgroundColor.r, m_BackgroundColor.g, m_BackgroundColor.b, m_BackgroundColor.a);
    rootPanel.ParentIndex = -1;
    AddNode(rootPanel);

    // 2. Health Bar Background & Fill
    UIWidgetNodeDef healthBg;
    healthBg.Type = "UIBorder";
    healthBg.ID = "Health_Bg";
    healthBg.Position = {m_HUDPosition.x + 10.0f, m_HUDPosition.y + 10.0f};
    healthBg.Size = {220.0f, 16.0f};
    healthBg.Color = TEVector4(0.2f, 0.2f, 0.2f, 1.0f);
    healthBg.ParentIndex = 0;
    AddNode(healthBg);

    UIWidgetNodeDef healthFill;
    healthFill.Type = "UIBorder";
    healthFill.ID = "Health_Fill";
    healthFill.Position = {m_HUDPosition.x + 10.0f, m_HUDPosition.y + 10.0f};
    healthFill.Size = {220.0f, 16.0f};
    healthFill.Color = TEVector4(m_HealthBarColor.r, m_HealthBarColor.g, m_HealthBarColor.b, m_HealthBarColor.a);
    healthFill.ParentIndex = 1;
    AddNode(healthFill);

    // 3. Stamina Bar Background & Fill
    UIWidgetNodeDef staminaBg;
    staminaBg.Type = "UIBorder";
    staminaBg.ID = "Stamina_Bg";
    staminaBg.Position = {m_HUDPosition.x + 10.0f, m_HUDPosition.y + 32.0f};
    staminaBg.Size = {220.0f, 10.0f};
    staminaBg.Color = TEVector4(0.2f, 0.2f, 0.2f, 1.0f);
    staminaBg.ParentIndex = 0;
    AddNode(staminaBg);

    UIWidgetNodeDef staminaFill;
    staminaFill.Type = "UIBorder";
    staminaFill.ID = "Stamina_Fill";
    staminaFill.Position = {m_HUDPosition.x + 10.0f, m_HUDPosition.y + 32.0f};
    staminaFill.Size = {220.0f, 10.0f};
    staminaFill.Color = TEVector4(m_StaminaBarColor.r, m_StaminaBarColor.g, m_StaminaBarColor.b, m_StaminaBarColor.a);
    staminaFill.ParentIndex = 3;
    AddNode(staminaFill);

    // 4. Score Display
    UIWidgetNodeDef scoreText;
    scoreText.Type = "UIButton";
    scoreText.ID = "Score_Text";
    scoreText.Position = {m_HUDPosition.x + 10.0f, m_HUDPosition.y + 50.0f};
    scoreText.Size = {140.0f, 24.0f};
    scoreText.Text = m_ScorePrefix + "0";
    scoreText.ParentIndex = 0;
    AddNode(scoreText);

    // 5. Survival Timer Display
    UIWidgetNodeDef timerText;
    timerText.Type = "UIButton";
    timerText.ID = "Timer_Text";
    timerText.Position = {m_HUDPosition.x + 160.0f, m_HUDPosition.y + 50.0f};
    timerText.Size = {140.0f, 24.0f};
    timerText.Text = "Time: 0.0s";
    timerText.ParentIndex = 0;
    AddNode(timerText);
}

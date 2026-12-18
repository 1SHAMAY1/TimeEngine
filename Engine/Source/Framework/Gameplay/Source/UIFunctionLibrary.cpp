#include "PreRequisites.h"
#include "UIFunctionLibrary.hpp"
#include "UIWidgetComponent.hpp"
#include "UIAsset.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("UI.LoadUIAsset", &UIFunctionLibrary::LoadUIAsset)
TE_FUNCTION("UI.SetVisible", &UIFunctionLibrary::SetVisible)
TE_FUNCTION("UI.IsVisible", &UIFunctionLibrary::IsVisible)
TE_FUNCTION("UI.PushScreen", &UIFunctionLibrary::PushScreen)
TE_FUNCTION("UI.PopScreen", &UIFunctionLibrary::PopScreen)
TE_FUNCTION("UI.ActivateWidget", &UIFunctionLibrary::ActivateWidget)
TE_FUNCTION("UI.DeactivateWidget", &UIFunctionLibrary::DeactivateWidget)
TE_FUNCTION("UI.SetWidgetPosition", &UIFunctionLibrary::SetWidgetPosition)
TE_FUNCTION("UI.SetWidgetSize", &UIFunctionLibrary::SetWidgetSize)
TE_FUNCTION("UI.SetWidgetText", &UIFunctionLibrary::SetWidgetText)
TE_FUNCTION("UI.SetWidgetColor", &UIFunctionLibrary::SetWidgetColor)
TE_FUNCTION("UI.SetProgressBarValue", &UIFunctionLibrary::SetProgressBarValue)
TE_FUNCTION("UI.BindScript", &UIFunctionLibrary::BindScript)

static UIWidgetComponent *GetUIComp(uint32_t entityID)
{
    auto scene = SceneManager::Get().GetActiveScene();
    if (!scene)
        return nullptr;

    EntityManager &em = scene->GetEntityManager();
    Entity e(static_cast<EntityID>(entityID), &em);
    if (!e.IsValid())
        return nullptr;

    return e.GetComponent<UIWidgetComponent>();
}

bool UIFunctionLibrary::LoadUIAsset(uint32_t entityID, const TEString &assetPath)
{
    auto *comp = GetUIComp(entityID);
    if (comp)
    {
        comp->UIAssetPath = assetPath;
        return comp->LoadFromUIAsset(assetPath);
    }
    return false;
}

void UIFunctionLibrary::SetVisible(uint32_t entityID, bool visible)
{
    auto *comp = GetUIComp(entityID);
    if (comp)
    {
        comp->Visible = visible;
        if (comp->GetWidget())
            comp->GetWidget()->SetVisible(visible);
    }
}

bool UIFunctionLibrary::IsVisible(uint32_t entityID)
{
    auto *comp = GetUIComp(entityID);
    return comp ? comp->Visible : false;
}

void UIFunctionLibrary::PushScreen(uint32_t entityID, const TEString &screenAssetPath)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        UIAsset asset;
        if (asset.LoadFromFile(screenAssetPath))
        {
            auto screenWidget = asset.InstantiateWidgetTree();
            if (screenWidget)
            {
                comp->GetWidget()->PushScreen(screenWidget);
            }
        }
    }
}

void UIFunctionLibrary::PopScreen(uint32_t entityID)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        comp->GetWidget()->PopScreen();
    }
}

void UIFunctionLibrary::ActivateWidget(uint32_t entityID)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        comp->GetWidget()->Activate();
    }
}

void UIFunctionLibrary::DeactivateWidget(uint32_t entityID)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        comp->GetWidget()->Deactivate();
    }
}

void UIFunctionLibrary::SetWidgetPosition(uint32_t entityID, const TEString &widgetID, float x, float y)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            target->SetPosition({x, y});
        }
    }
}

void UIFunctionLibrary::SetWidgetSize(uint32_t entityID, const TEString &widgetID, float width, float height)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            target->SetSize({width, height});
        }
    }
}

void UIFunctionLibrary::SetWidgetText(uint32_t entityID, const TEString &widgetID, const TEString &text)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            auto btn = DynamicCastRef<UIButton>(target);
            if (btn)
            {
                btn->SetLabel(text);
            }
        }
    }
}

void UIFunctionLibrary::SetWidgetColor(uint32_t entityID, const TEString &widgetID, float r, float g, float b, float a)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            auto border = DynamicCastRef<UIBorder>(target);
            if (border)
            {
                border->SetCustomBackgroundColor(TEVector4(r, g, b, a));
            }
            auto btn = DynamicCastRef<UIButton>(target);
            if (btn)
            {
                btn->SetCustomNormalColor(TEVector4(r, g, b, a));
            }
        }
    }
}

void UIFunctionLibrary::SetProgressBarValue(uint32_t entityID, const TEString &widgetID, float value)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            auto slider = DynamicCastRef<UISlider>(target);
            if (slider)
            {
                slider->SetValue(value);
            }
        }
    }
}

void UIFunctionLibrary::BindScript(uint32_t entityID, const TEString &widgetID, const TEString &scriptPath)
{
    auto *comp = GetUIComp(entityID);
    if (comp && comp->GetWidget())
    {
        auto target = comp->GetWidget()->FindWidget(widgetID);
        if (target)
        {
            target->SetTScriptBinding(scriptPath);
        }
    }
}

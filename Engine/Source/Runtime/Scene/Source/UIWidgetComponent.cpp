#include "PreRequisites.h"
#include "UIWidgetComponent.hpp"
#include "UIAsset.hpp"
#include "Renderer2D.hpp"

void UIWidgetComponent::OnAttach()
{
    if (!UIAssetPath.empty())
    {
        LoadFromUIAsset(UIAssetPath);
    }
}

void UIWidgetComponent::OnDetach()
{
    if (m_RootWidget && m_RootWidget->IsInViewport())
    {
        m_RootWidget->RemoveFromViewport();
    }
}

void UIWidgetComponent::Tick(float deltaTime)
{
    if (m_RootWidget && Visible)
    {
        m_RootWidget->OnUpdate(deltaTime);
    }
}

void UIWidgetComponent::OnPropertyChanged(const TEString &propertyName)
{
    if (propertyName == "UIAssetPath")
    {
        if (!UIAssetPath.empty())
            LoadFromUIAsset(UIAssetPath);
        else
            m_RootWidget = nullptr;
    }
    else if (propertyName == "DrawSize" && m_RootWidget)
    {
        m_RootWidget->SetSize(DrawSize);
    }
    else if (propertyName == "Visible" && m_RootWidget)
    {
        m_RootWidget->SetVisible(Visible);
    }
    else if (propertyName == "Interactable" && m_RootWidget)
    {
        m_RootWidget->SetEnabled(Interactable);
    }
}

bool UIWidgetComponent::LoadFromUIAsset(const TEString &path)
{
    const bool wasInViewport = (m_RootWidget && m_RootWidget->IsInViewport());
    const int prevZOrder = wasInViewport ? m_RootWidget->GetZOrder() : 0;
    if (wasInViewport)
    {
        m_RootWidget->RemoveFromViewport();
    }

    UIAsset asset;
    if (asset.LoadFromFile(path))
    {
        m_RootWidget = asset.InstantiateWidgetTree();
        if (m_RootWidget)
        {
            m_RootWidget->SetSize(DrawSize);
            m_RootWidget->SetVisible(Visible);
            m_RootWidget->SetEnabled(Interactable);
            if (wasInViewport)
            {
                m_RootWidget->AddToViewport(prevZOrder);
            }
        }
        return true;
    }
    return false;
}

void UIWidgetComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                                 const TERef<Material> &material) const
{
    (void)material;
    if (!Visible || !renderer)
        return;

    // Only draw a wireframe bounds indicator when no UIAsset widget tree is loaded.
    if (m_RootWidget)
        return;

    const float kThickness = 0.03f;
    const float hx = DrawSize.x * 0.5f;
    const float hy = DrawSize.y * 0.5f;
    TEVector4 c0 = worldModel * TEVector4(-hx, -hy, 0.0f, 1.0f);
    TEVector4 c1 = worldModel * TEVector4(hx, -hy, 0.0f, 1.0f);
    TEVector4 c2 = worldModel * TEVector4(hx, hy, 0.0f, 1.0f);
    TEVector4 c3 = worldModel * TEVector4(-hx, hy, 0.0f, 1.0f);
    TEColor col(0.25f, 0.85f, 1.0f, 0.75f);
    renderer->DrawLine(TEVector2(c0.x, c0.y), TEVector2(c1.x, c1.y), kThickness, col);
    renderer->DrawLine(TEVector2(c1.x, c1.y), TEVector2(c2.x, c2.y), kThickness, col);
    renderer->DrawLine(TEVector2(c2.x, c2.y), TEVector2(c3.x, c3.y), kThickness, col);
    renderer->DrawLine(TEVector2(c3.x, c3.y), TEVector2(c0.x, c0.y), kThickness, col);
}

#include "PreRequisites.h"
#include "CanvasLayerComponent.hpp"

void CanvasLayerComponent::OnAttach()
{
    if (!HUDLayoutPath.IsEmpty())
    {
        LoadHUDLayout(HUDLayoutPath);
    }
}

void CanvasLayerComponent::Tick(float deltaTime)
{
    if (!Visible)
        return;

    m_ElapsedTime += deltaTime;

    if (m_HUDLayout)
    {
        m_HUDLayout->ReloadIfChanged();
    }
}

void CanvasLayerComponent::Draw()
{
    if (!Visible)
        return;

    if (m_HUDScene)
    {
        m_HUDScene->SyncAndRender(m_ElapsedTime);
    }

    if (m_HUDLayout)
    {
        m_HUDLayout->Render();
    }
}

bool CanvasLayerComponent::LoadHUDLayout(const TEString &path)
{
    HUDLayoutPath = path;
    if (!m_HUDLayout)
        m_HUDLayout = CreateRef<TimeHUDLayout>();
    return m_HUDLayout->LoadFromFile(path);
}

TERef<TimeHUDLayout> CanvasLayerComponent::GetHUDLayout()
{
    if (!m_HUDLayout)
        m_HUDLayout = CreateRef<TimeHUDLayout>();
    return m_HUDLayout;
}

TERef<TimeHUDScene> CanvasLayerComponent::GetHUDScene()
{
    if (!m_HUDScene)
        m_HUDScene = CreateRef<TimeHUDScene>();
    return m_HUDScene;
}

TERef<TimeHUDCache> CanvasLayerComponent::GetHUDCache()
{
    if (!m_HUDCache)
        m_HUDCache = CreateRef<TimeHUDCache>();
    return m_HUDCache;
}

TERef<TimeHUDNav> CanvasLayerComponent::GetHUDNav()
{
    if (!m_HUDNav)
        m_HUDNav = CreateRef<TimeHUDNav>();
    return m_HUDNav;
}

TERef<TimeHUDAnim> CanvasLayerComponent::GetHUDAnim()
{
    if (!m_HUDAnim)
        m_HUDAnim = CreateRef<TimeHUDAnim>();
    return m_HUDAnim;
}

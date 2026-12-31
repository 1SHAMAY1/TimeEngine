#include "PreRequisites.h"
#include "UIWidgetComponent.hpp"
#include "UIAsset.hpp"
#include "EntityManager.hpp"
#include "UI/UIComponents.hpp"
#include "Renderer2D.hpp"

void UIWidgetComponent::OnAttach() {}

void UIWidgetComponent::OnDetach()
{
    m_SpawnedRootEntity = 0;
    m_SpawnedAssetPath.Clear();
}

void UIWidgetComponent::Tick(float deltaTime) { (void)deltaTime; }

void UIWidgetComponent::OnPropertyChanged(const TEString &propertyName)
{
    if (propertyName == "UIAssetPath")
    {
        m_SpawnedAssetPath.Clear();
    }
}

EntityID UIWidgetComponent::EnsureSpawned(EntityManager &em, EntityID ownerEntity)
{
    if (UIAssetPath.IsEmpty())
    {
        Despawn(em);
        return 0;
    }

    if (m_SpawnedRootEntity != 0 && em.IsValid(m_SpawnedRootEntity) && m_SpawnedAssetPath == UIAssetPath)
    {
        SyncRuntimeState(em);
        return m_SpawnedRootEntity;
    }

    Despawn(em);
    m_SpawnedRootEntity = UIAsset::SpawnAssetIntoECS(em, UIAssetPath, ownerEntity);
    if (m_SpawnedRootEntity != 0)
    {
        m_SpawnedAssetPath = UIAssetPath;
        SyncRuntimeState(em);
    }
    return m_SpawnedRootEntity;
}

void UIWidgetComponent::Despawn(EntityManager &em)
{
    if (m_SpawnedRootEntity != 0)
    {
        UIAsset::DespawnFromECS(em, m_SpawnedRootEntity);
        m_SpawnedRootEntity = 0;
    }
    m_SpawnedAssetPath.Clear();
}

void UIWidgetComponent::SyncRuntimeState(EntityManager &em)
{
    if (m_SpawnedRootEntity == 0 || !em.IsValid(m_SpawnedRootEntity))
        return;

    if (auto *rc = em.GetComponent<HUDRectComponent>(m_SpawnedRootEntity))
    {
        rc->Visible = Visible;
        if (DrawSize.x > 0.0f && DrawSize.y > 0.0f && rc->AnchorMin.x == rc->AnchorMax.x &&
            rc->AnchorMin.y == rc->AnchorMax.y)
        {
            rc->Size = DrawSize;
        }
    }
    if (auto *cv = em.GetComponent<HUDCanvasComponent>(m_SpawnedRootEntity))
    {
        cv->Visible = Visible;
        cv->Active = Visible;
        cv->InputEnabled = Interactable;
    }
}

void UIWidgetComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                                 const TERef<Material> &material) const
{
    (void)material;
    if (!Visible || !renderer)
        return;

    // Only draw a wireframe bounds indicator when no UIAsset ECS tree is spawned or assigned.
    if (m_SpawnedRootEntity != 0 || !UIAssetPath.IsEmpty())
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

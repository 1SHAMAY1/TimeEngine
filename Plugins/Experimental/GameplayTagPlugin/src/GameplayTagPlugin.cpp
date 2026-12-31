#include "GameplayTagPlugin.hpp"
#include "Log.h"
#include "GameplayTagManager.hpp"
#include "GameplayTagManagerLayer.hpp"
#include "GameplayTag.hpp"
#include "GameplayTagContainer.hpp"
#include "GameplayTagUtils.hpp"
#include "GameplayTagWidgets.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

void GameplayTagPlugin::OnLoad()
{
    TE_CORE_INFO("[GameplayTagPlugin] Initializing GameplayTagPlugin...");
    m_ManagerLayer = CreateScope<GameplayTagManagerLayer>();
    TE_CORE_INFO("[GameplayTagPlugin] GameplayTagPlugin initialized successfully with GameplayTagManagerLayer.");
}

void GameplayTagPlugin::OnUnload()
{
    TE_CORE_INFO("[GameplayTagPlugin] Unloading GameplayTagPlugin...");
    TEPropertyDrawerRegistry::Get().UnregisterTypeDrawerByName("GameplayTag");
    TEPropertyDrawerRegistry::Get().UnregisterTypeDrawerByName("GameplayTagContainer");
    if (m_ManagerLayer)
    {
        m_ManagerLayer.reset();
    }
    GameplayTagManager::Get().Clear();
    TE_CORE_INFO("[GameplayTagPlugin] GameplayTagPlugin unloaded.");
}

void GameplayTagPlugin::RegisterTests()
{
    TestRegistry::RegisterTest("GameplayTag", "HierarchicalTagMatching", false,
                               [](TestContext &ctx)
                               {
                                   GameplayTag tagEnemy("Actor.Enemy.Boss.Dragon");
                                   GameplayTag tagParent("Actor.Enemy");
                                   GameplayTag tagUnrelated("Actor.Player");

                                   TE_CHECK(tagEnemy.IsValid());
                                   TE_CHECK(tagEnemy.MatchesTag(tagParent));
                                   TE_CHECK(!tagEnemy.MatchesTag(tagUnrelated));
                                   TE_CHECK_EQ(tagEnemy.GetLeafName(), "Dragon");
                                   TE_CHECK_EQ(tagEnemy.GetRootName(), "Actor");
                                   TE_CHECK_EQ(tagEnemy.GetDepth(), 4);

                                   GameplayTagContainer container;
                                   container.AddTag(tagEnemy);
                                   TE_CHECK(container.HasTag(tagEnemy));
                                   TE_CHECK(container.HasTag(tagParent));
                                   TE_CHECK(!container.HasTag(tagUnrelated));

                                   TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("GameplayTag"));
                                   TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("GameplayTagContainer"));
                                   auto &refl = TEReflectionRegistry::Get();
                                   const TETypeId tagTypeId = refl.FindTypeId("GameplayTag");
                                   const TETypeId containerTypeId = refl.FindTypeId("GameplayTagContainer");
                                   TE_CHECK(tagTypeId != TE_INVALID_TYPE_ID);
                                   TE_CHECK(containerTypeId != TE_INVALID_TYPE_ID);
                                   TE_CHECK(TEPropertyDrawerRegistry::Get().HasTypeDrawer(tagTypeId));
                                   TE_CHECK(TEPropertyDrawerRegistry::Get().HasTypeDrawer(containerTypeId));
                               });
}

void GameplayTagPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    TEColor bgCol = TEColor::FromRGBA8(11, 32, 42, 255);
    TEColor borderCol = TEColor::FromRGBA8(2, 165, 255, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    // Angled tag polygon
    TEVector2 tagPts[5] = {TEVector2(min.x + 10.0f, min.y + 18.0f), TEVector2(min.x + 20.0f, min.y + 8.0f),
                           TEVector2(min.x + 38.0f, min.y + 8.0f), TEVector2(min.x + 38.0f, min.y + 38.0f),
                           TEVector2(min.x + 10.0f, min.y + 38.0f)};
    dl.AddConvexPolyFilled(tagPts, 5, TEColor::FromRGBA8(18, 56, 74, 255));
    dl.AddPolyline(tagPts, 5, TEColor::FromRGBA8(118, 190, 255, 255), 1.5f, true);

    // Tag hole eyelet
    dl.AddCircleFilled(TEVector2(min.x + 18.0f, min.y + 15.0f), 2.5f, TEColor::FromRGBA8(8, 22, 30, 255));
    dl.AddCircle(TEVector2(min.x + 18.0f, min.y + 15.0f), 2.5f, TEColor::FromRGBA8(141, 229, 246, 255), 10, 1.2f);

    // Subtag hierarchy notch lines
    dl.AddLine(TEVector2(min.x + 20.0f, min.y + 24.0f), TEVector2(min.x + 33.0f, min.y + 24.0f), TEColor::FromRGBA8(113, 204, 46, 255), 2.0f);
    dl.AddLine(TEVector2(min.x + 24.0f, min.y + 30.0f), TEVector2(min.x + 33.0f, min.y + 30.0f), TEColor::FromRGBA8(201, 206, 0, 255), 2.0f);
}

TE_DEFINE_PLUGIN(GameplayTagPlugin)

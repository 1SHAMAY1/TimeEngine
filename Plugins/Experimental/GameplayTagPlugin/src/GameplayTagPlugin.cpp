#include "GameplayTagPlugin.hpp"
#include "Log.h"
#include "GameplayTagManager.hpp"
#include "GameplayTagManagerLayer.hpp"
#include "GameplayTag.hpp"
#include "GameplayTagContainer.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

// ── Helper static functions for zero-overhead TE_FUNCTION reflection ───────
namespace {
    static bool TagMatchesTag(const TEString &tag1, const TEString &tag2)
    {
        return GameplayTag(tag1).MatchesTag(GameplayTag(tag2));
    }

    static bool TagIsValid(const TEString &tag)
    {
        return GameplayTag(tag).IsValid();
    }

    static bool TagRegister(const TEString &tag, const TEString &desc)
    {
        return GameplayTagManager::Get().RegisterTag(tag, desc).IsValid();
    }

    static bool TagRemove(const TEString &tag)
    {
        return GameplayTagManager::Get().RemoveTag(tag);
    }

    static bool TagIsRegistered(const TEString &tag)
    {
        return GameplayTagManager::Get().IsTagRegistered(tag);
    }

    static TEString TagGetParent(const TEString &tag)
    {
        return GameplayTag(tag).GetParentTag().ToString();
    }

    static TEString TagGetLeafName(const TEString &tag)
    {
        return GameplayTag(tag).GetLeafName();
    }

    static TEString TagGetRootName(const TEString &tag)
    {
        return GameplayTag(tag).GetRootName();
    }

    static TEString TagGetDescription(const TEString &tag)
    {
        return GameplayTagManager::Get().GetTagDescription(GameplayTag(tag));
    }

    static size_t TagGetCount()
    {
        return GameplayTagManager::Get().GetTagCount();
    }

    static void TagClearAll()
    {
        GameplayTagManager::Get().Clear();
    }
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("GameplayTag.MatchesTag", &TagMatchesTag)
TE_FUNCTION("GameplayTag.IsValid", &TagIsValid)
TE_FUNCTION("GameplayTag.RegisterTag", &TagRegister)
TE_FUNCTION("GameplayTag.RemoveTag", &TagRemove)
TE_FUNCTION("GameplayTag.IsTagRegistered", &TagIsRegistered)
TE_FUNCTION("GameplayTag.GetParentTag", &TagGetParent)
TE_FUNCTION("GameplayTag.GetLeafName", &TagGetLeafName)
TE_FUNCTION("GameplayTag.GetRootName", &TagGetRootName)
TE_FUNCTION("GameplayTag.GetTagDescription", &TagGetDescription)
TE_FUNCTION("GameplayTag.GetRegisteredTagsCount", &TagGetCount)
TE_FUNCTION("GameplayTag.ClearAllTags", &TagClearAll)

void GameplayTagPlugin::OnLoad()
{
    TE_CORE_INFO("[GameplayTagPlugin] Initializing GameplayTagPlugin...");
    m_ManagerLayer = CreateScope<GameplayTagManagerLayer>();
    TE_CORE_INFO("[GameplayTagPlugin] GameplayTagPlugin initialized successfully with GameplayTagManagerLayer.");
}

void GameplayTagPlugin::OnUnload()
{
    TE_CORE_INFO("[GameplayTagPlugin] Unloading GameplayTagPlugin...");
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
                               });
}

void GameplayTagPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    unsigned int bgCol = 0xFF2A200B;
    unsigned int borderCol = 0xFFFFA502;
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 0, 1.0f);

    // Angled tag polygon
    TEVector2 tagPts[5] = {TEVector2(min.x + 10.0f, min.y + 18.0f), TEVector2(min.x + 20.0f, min.y + 8.0f),
                           TEVector2(min.x + 38.0f, min.y + 8.0f), TEVector2(min.x + 38.0f, min.y + 38.0f),
                           TEVector2(min.x + 10.0f, min.y + 38.0f)};
    dl.AddConvexPolyFilled(tagPts, 5, 0xFF4A3812);
    dl.AddPolyline(tagPts, 5, 0xFFFFBE76, 1, 1.5f);

    // Tag hole eyelet
    dl.AddCircleFilled(TEVector2(min.x + 18.0f, min.y + 15.0f), 2.5f, 0xFF1E1608);
    dl.AddCircle(TEVector2(min.x + 18.0f, min.y + 15.0f), 2.5f, 0xFFF6E58D, 10, 1.2f);

    // Subtag hierarchy notch lines
    dl.AddLine(TEVector2(min.x + 20.0f, min.y + 24.0f), TEVector2(min.x + 33.0f, min.y + 24.0f), 0xFF2ECC71, 2.0f);
    dl.AddLine(TEVector2(min.x + 24.0f, min.y + 30.0f), TEVector2(min.x + 33.0f, min.y + 30.0f), 0xFF00CEC9, 2.0f);
}

TE_REGISTER_PLUGIN(GameplayTagPlugin)

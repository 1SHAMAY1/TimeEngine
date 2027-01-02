#include "GameplayTagPlugin.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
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

struct DefaultGameplayTags
{
    // Actor / Identity
    static const GameplayTag Actor_Player;
    static const GameplayTag Actor_NPC;
    static const GameplayTag Actor_Enemy;
    static const GameplayTag Actor_Enemy_Boss;

    // Team
    static const GameplayTag Team_Player;
    static const GameplayTag Team_Enemy;
    static const GameplayTag Team_Neutral;

    // State
    static const GameplayTag State_Idle;
    static const GameplayTag State_Moving;
    static const GameplayTag State_Alive;
    static const GameplayTag State_Dead;
    static const GameplayTag State_Stunned;
    static const GameplayTag State_Invulnerable;

    // Damage
    static const GameplayTag Damage_Physical;
    static const GameplayTag Damage_Magical;
    static const GameplayTag Damage_Fire;
    static const GameplayTag Damage_Poison;
    static const GameplayTag Damage_True;

    // Input & UI
    static const GameplayTag Input_Blocked;
    static const GameplayTag UI_Paused;
    static const GameplayTag UI_ModalOpen;

    // Time Manipulation
    static const GameplayTag Time_Rewinding;
    static const GameplayTag Time_SlowMotion;
    static const GameplayTag Time_Frozen;
    static const GameplayTag Time_Immune;
};

// Actor / Identity
const GameplayTag DefaultGameplayTags::Actor_Player =
    GameplayTagManager::Get().RegisterNativeTag("Actor.Player", "Identifies a player-controlled actor");
const GameplayTag DefaultGameplayTags::Actor_NPC =
    GameplayTagManager::Get().RegisterNativeTag("Actor.NPC", "Identifies a non-player character");
const GameplayTag DefaultGameplayTags::Actor_Enemy =
    GameplayTagManager::Get().RegisterNativeTag("Actor.Enemy", "Identifies an enemy actor");
const GameplayTag DefaultGameplayTags::Actor_Enemy_Boss =
    GameplayTagManager::Get().RegisterNativeTag("Actor.Enemy.Boss", "Identifies a boss enemy actor");

// Team
const GameplayTag DefaultGameplayTags::Team_Player =
    GameplayTagManager::Get().RegisterNativeTag("Team.Player", "Belongs to the player team");
const GameplayTag DefaultGameplayTags::Team_Enemy =
    GameplayTagManager::Get().RegisterNativeTag("Team.Enemy", "Belongs to the enemy team");
const GameplayTag DefaultGameplayTags::Team_Neutral =
    GameplayTagManager::Get().RegisterNativeTag("Team.Neutral", "Belongs to a neutral faction");

// State
const GameplayTag DefaultGameplayTags::State_Idle =
    GameplayTagManager::Get().RegisterNativeTag("State.Idle", "Entity is idle");
const GameplayTag DefaultGameplayTags::State_Moving =
    GameplayTagManager::Get().RegisterNativeTag("State.Moving", "Entity is currently moving");
const GameplayTag DefaultGameplayTags::State_Alive =
    GameplayTagManager::Get().RegisterNativeTag("State.Alive", "Entity is alive");
const GameplayTag DefaultGameplayTags::State_Dead =
    GameplayTagManager::Get().RegisterNativeTag("State.Dead", "Entity is dead");
const GameplayTag DefaultGameplayTags::State_Stunned =
    GameplayTagManager::Get().RegisterNativeTag("State.Stunned", "Entity is stunned and cannot act");
const GameplayTag DefaultGameplayTags::State_Invulnerable =
    GameplayTagManager::Get().RegisterNativeTag("State.Invulnerable", "Entity is immune to damage");

// Damage
const GameplayTag DefaultGameplayTags::Damage_Physical =
    GameplayTagManager::Get().RegisterNativeTag("Damage.Physical", "Physical damage type");
const GameplayTag DefaultGameplayTags::Damage_Magical =
    GameplayTagManager::Get().RegisterNativeTag("Damage.Magical", "Magical damage type");
const GameplayTag DefaultGameplayTags::Damage_Fire =
    GameplayTagManager::Get().RegisterNativeTag("Damage.Fire", "Fire elemental damage");
const GameplayTag DefaultGameplayTags::Damage_Poison =
    GameplayTagManager::Get().RegisterNativeTag("Damage.Poison", "Poison damage over time");
const GameplayTag DefaultGameplayTags::Damage_True =
    GameplayTagManager::Get().RegisterNativeTag("Damage.True", "Unmitigated true damage");

// Input & UI
const GameplayTag DefaultGameplayTags::Input_Blocked =
    GameplayTagManager::Get().RegisterNativeTag("Input.Blocked", "Player input is currently blocked");
const GameplayTag DefaultGameplayTags::UI_Paused =
    GameplayTagManager::Get().RegisterNativeTag("UI.Paused", "Game is paused via UI");
const GameplayTag DefaultGameplayTags::UI_ModalOpen =
    GameplayTagManager::Get().RegisterNativeTag("UI.ModalOpen", "A modal UI dialog is open");

// Time Manipulation
const GameplayTag DefaultGameplayTags::Time_Rewinding =
    GameplayTagManager::Get().RegisterNativeTag("Time.Rewinding", "Simulation or entity is rewinding time");
const GameplayTag DefaultGameplayTags::Time_SlowMotion =
    GameplayTagManager::Get().RegisterNativeTag("Time.SlowMotion", "Slow-motion time scale is active");
const GameplayTag DefaultGameplayTags::Time_Frozen =
    GameplayTagManager::Get().RegisterNativeTag("Time.Frozen", "Time is frozen for this entity or world");
const GameplayTag DefaultGameplayTags::Time_Immune =
    GameplayTagManager::Get().RegisterNativeTag("Time.Immune", "Entity is immune to time manipulation effects");

void GameplayTagPlugin::OnLoad()
{
    TE_CORE_INFO("[GameplayTagPlugin] Initializing GameplayTagPlugin...");
    m_ManagerLayer = CreateScope<GameplayTagManagerLayer>();
    TE_CORE_INFO("[GameplayTagPlugin] GameplayTagPlugin initialized successfully with GameplayTagManagerLayer.");
}

void GameplayTagPlugin::OnUnload()
{
    TE_CORE_INFO("[GameplayTagPlugin] Unloading GameplayTagPlugin...");
    EditorWorld::UnregisterSettingsPage("Project.GameplayTags");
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
    dl.AddLine(TEVector2(min.x + 20.0f, min.y + 24.0f), TEVector2(min.x + 33.0f, min.y + 24.0f),
               TEColor::FromRGBA8(113, 204, 46, 255), 2.0f);
    dl.AddLine(TEVector2(min.x + 24.0f, min.y + 30.0f), TEVector2(min.x + 33.0f, min.y + 30.0f),
               TEColor::FromRGBA8(201, 206, 0, 255), 2.0f);
}

TE_DEFINE_PLUGIN(GameplayTagPlugin)

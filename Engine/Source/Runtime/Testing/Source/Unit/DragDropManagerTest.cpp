#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Events/ApplicationEvent.h"
#include "Events/Event.h"

TE_TEST_CASE(DragDropManager, RegistryDynamicRegistration)
{
    const auto savedRules = EditorWorld::GetDragDropRules();
    EditorWorld::ClearDragDropRules();

    DragDropRule ruleA;
    ruleA.RuleId = "Test.RuleA";
    ruleA.PayloadType = "TEST_PAYLOAD_A";
    ruleA.TargetContext = "TestViewport";
    ruleA.Priority = 10;

    DragDropRule ruleB;
    ruleB.RuleId = "Test.RuleB";
    ruleB.PayloadType = "TEST_PAYLOAD_B";
    ruleB.TargetContext = "TestInspector";
    ruleB.Priority = 20;

    EditorWorld::RegisterDragDropRule(ruleA);
    EditorWorld::RegisterDragDropRule(ruleB);

    const auto &rules = EditorWorld::GetDragDropRules();
    TE_CHECK_EQ(rules.Size(), 2);
    // Highest priority should be first
    TE_CHECK_EQ(rules[0].Priority, 20);
    TE_CHECK_EQ(rules[1].Priority, 10);

    const DragDropRule *found = EditorWorld::FindDragDropRule("TEST_PAYLOAD_A", "TestViewport");
    TE_CHECK(found != nullptr);
    TE_CHECK_EQ(found->Priority, 10);

    EditorWorld::ClearDragDropRules();
    TE_CHECK_EQ(EditorWorld::GetDragDropRules().Size(), 0);
    for (size_t i = 0; i < savedRules.Num(); ++i)
        EditorWorld::RegisterDragDropRule(savedRules[i]);
}

TE_TEST_CASE(DragDropManager, RegistryPriorityOverride)
{
    const auto savedRules = EditorWorld::GetDragDropRules();
    EditorWorld::ClearDragDropRules();

    DragDropRule defaultRule;
    defaultRule.RuleId = "Test.Default";
    defaultRule.PayloadType = TE_DND_ASSET_PATH;
    defaultRule.TargetContext = "Viewport";
    defaultRule.Priority = 10;

    DragDropRule pluginOverride;
    pluginOverride.RuleId = "Test.PluginOverride";
    pluginOverride.PayloadType = TE_DND_ASSET_PATH;
    pluginOverride.TargetContext = "Viewport";
    pluginOverride.Priority = 100;

    EditorWorld::RegisterDragDropRule(defaultRule);
    EditorWorld::RegisterDragDropRule(pluginOverride);

    const DragDropRule *found = EditorWorld::FindDragDropRule(TE_DND_ASSET_PATH, "Viewport");
    TE_CHECK(found != nullptr);
    TE_CHECK_EQ(found->Priority, 100);

    EditorWorld::ClearDragDropRules();
    for (size_t i = 0; i < savedRules.Num(); ++i)
        EditorWorld::RegisterDragDropRule(savedRules[i]);
}

TE_TEST_CASE(DragDropManager, RegistryWildcardMatching)
{
    const auto savedRules = EditorWorld::GetDragDropRules();
    EditorWorld::ClearDragDropRules();

    DragDropRule universalRule;
    universalRule.RuleId = "Test.Universal";
    universalRule.PayloadType = "*";
    universalRule.TargetContext = "*";
    universalRule.Priority = 5;
    EditorWorld::RegisterDragDropRule(universalRule);

    const DragDropRule *found = EditorWorld::FindDragDropRule("CUSTOM_PAYLOAD", "AnyRandomPanel");
    TE_CHECK(found != nullptr);
    TE_CHECK_EQ(found->Priority, 5);

    EditorWorld::ClearDragDropRules();
    for (size_t i = 0; i < savedRules.Num(); ++i)
        EditorWorld::RegisterDragDropRule(savedRules[i]);
}

TE_TEST_CASE(DragDropManager, SinglePathEncodingDecoding)
{
    TEArray<TEString> paths;
    paths.Add("Assets/Textures/My Sprite With Spaces.png");

    auto encoded = EditorDragDropSystem::EncodeStringArray(paths);
    TE_CHECK(!encoded.IsEmpty());

    auto decoded = EditorDragDropSystem::DecodeStringArray(encoded.GetData(), encoded.Size());
    TE_CHECK_EQ(decoded.Size(), 1);
    TE_CHECK_EQ(decoded[0], "Assets/Textures/My Sprite With Spaces.png");
}

TE_TEST_CASE(DragDropManager, BatchPathArrayEncodingDecoding)
{
    TEArray<TEString> paths;
    paths.Add("Assets/Scenes/Main.teasset");
    paths.Add("Assets/Textures/Player.png");
    paths.Add("Assets/Audio/BGM/Track_01.wav");
    paths.Add("Assets/Prefabs/Enemy_Boss_v2.teprefab");

    auto encoded = EditorDragDropSystem::EncodeStringArray(paths);
    TE_CHECK(!encoded.IsEmpty());

    auto decoded = EditorDragDropSystem::DecodeStringArray(encoded.GetData(), encoded.Size());
    TE_CHECK_EQ(decoded.Size(), 4);
    TE_CHECK_EQ(decoded[0], "Assets/Scenes/Main.teasset");
    TE_CHECK_EQ(decoded[1], "Assets/Textures/Player.png");
    TE_CHECK_EQ(decoded[2], "Assets/Audio/BGM/Track_01.wav");
    TE_CHECK_EQ(decoded[3], "Assets/Prefabs/Enemy_Boss_v2.teprefab");
}

TE_TEST_CASE(DragDropManager, BatchEntityArrayEncodingDecoding)
{
    TEArray<uint64_t> entities;
    entities.Add(1001);
    entities.Add(2048);
    entities.Add(999999);

    auto encoded = EditorDragDropSystem::EncodeEntityArray(entities);
    TE_CHECK(!encoded.IsEmpty());

    auto decoded = EditorDragDropSystem::DecodeEntityArray(encoded.GetData(), encoded.Size());
    TE_CHECK_EQ(decoded.Size(), 3);
    TE_CHECK_EQ(decoded[0], 1001);
    TE_CHECK_EQ(decoded[1], 2048);
    TE_CHECK_EQ(decoded[2], 999999);
}

TE_TEST_CASE(DragDropManager, EmptyAndNullPayloadHandling)
{
    auto decodedNull = EditorDragDropSystem::DecodeStringArray(nullptr, 0);
    TE_CHECK(decodedNull.IsEmpty());

    TEArray<uint8_t> garbageData;
    garbageData.Add(0x00);
    garbageData.Add(0x01);
    auto decodedGarbage = EditorDragDropSystem::DecodeStringArray(garbageData.GetData(), garbageData.Size());
    TE_CHECK(decodedGarbage.IsEmpty());

    auto decodedEntityNull = EditorDragDropSystem::DecodeEntityArray(nullptr, 0);
    TE_CHECK(decodedEntityNull.IsEmpty());
}

TE_TEST_CASE(DragDropManager, ExtensionValidationSingleAndMulti)
{
    TE_CHECK(EditorDragDropSystem::ValidateExtension("Player.png", ".png"));
    TE_CHECK(EditorDragDropSystem::ValidateExtension("Player.PNG", ".png"));
    TE_CHECK(!EditorDragDropSystem::ValidateExtension("Player.png", ".teasset"));

    TE_CHECK(EditorDragDropSystem::ValidateExtension("icon.jpg", ".png,.jpg,.jpeg,.tga"));
    TE_CHECK(EditorDragDropSystem::ValidateExtension("texture.TGA", ".png,.jpg,.jpeg,.tga"));
    TE_CHECK(!EditorDragDropSystem::ValidateExtension("sound.wav", ".png,.jpg,.jpeg,.tga"));

    TE_CHECK(EditorDragDropSystem::ValidateExtension("file.xyz", "*"));
    TE_CHECK(EditorDragDropSystem::ValidateExtension("file.xyz", ""));
}

TE_TEST_CASE(DragDropManager, WindowDropEventDispatching)
{
    TEArray<TEString> droppedPaths;
    droppedPaths.Add("C:/Users/User/Desktop/CoolTexture.png");
    droppedPaths.Add("C:/Users/User/Desktop/Sound.wav");

    WindowDropEvent dropEvent(droppedPaths, TEVector2(400.0f, 300.0f));
    TE_CHECK_EQ(dropEvent.GetPathCount(), 2);
    TE_CHECK_EQ(dropEvent.GetDropPos().x, 400.0f);
    TE_CHECK_EQ(dropEvent.GetDropPos().y, 300.0f);
    TE_CHECK(dropEvent.IsInCategory(EventCategoryApplication));
    TE_CHECK(!dropEvent.Handled());

    bool handled = false;
    EventDispatcher dispatcher(dropEvent);
    dispatcher.Dispatch<WindowDropEvent>(
        [&](WindowDropEvent &e) -> bool
        {
            handled = true;
            TE_CHECK_EQ(e.GetPathCount(), 2);
            TE_CHECK_EQ(e.GetPaths()[0], "C:/Users/User/Desktop/CoolTexture.png");
            return true;
        });

    TE_CHECK(handled);
    TE_CHECK(dropEvent.Handled());
}

TE_TEST_CASE(DragDropManager, FolderMoveSelfDropValidation)
{
    TEString folderA = "Assets/Textures";
    TEString subFolder = "Assets/Textures/Icons";

    TE_CHECK(subFolder.StartsWith(folderA));
    TE_CHECK_EQ(subFolder.GetParentPath(), folderA);
}

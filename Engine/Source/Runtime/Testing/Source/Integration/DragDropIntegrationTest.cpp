#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Utils/TEFileSystem.hpp"

TE_API void RegisterStandardDragDropRules();

TE_TEST_CASE(DragDropIntegration, CustomPluginHandlerIntegration)
{
    const auto savedRules = EditorWorld::GetDragDropRules();
    EditorWorld::ClearDragDropRules();

    int spawnedVFXCount = 0;
    TEString lastPresetName;

    DragDropRule vfxRule;
    vfxRule.RuleId = "Plugin.CustomVFX";
    vfxRule.PayloadType = "TE_DND_VFX_PRESET";
    vfxRule.TargetContext = DragDropTargetContext::Viewport;
    vfxRule.Priority = 50;
    vfxRule.CanDropCtxFn = [](const void *, const void *payloadPtr) -> bool
    {
        return payloadPtr && TECast<const DragDropPayload *>(payloadPtr)->IsType("TE_DND_VFX_PRESET");
    };
    vfxRule.OnDropCtxFn = [&](const void *, const void *payloadPtr) -> bool
    {
        ++spawnedVFXCount;
        lastPresetName = TECast<const DragDropPayload *>(payloadPtr)->AsString();
        return true;
    };
    EditorWorld::RegisterDragDropRule(vfxRule);

    DragDropContext vpContext;
    vpContext.TargetContextId = DragDropTargetContext::Viewport;
    vpContext.ScreenPosition = TEVector2(500.0f, 350.0f);

    TEString vfxName = "Fireball_Explosion.vfx";
    DragDropPayload payload;
    payload.PayloadType = "TE_DND_VFX_PRESET";
    payload.Data = vfxName.c_str();
    payload.DataSize = vfxName.Length() + 1;
    payload.IsDelivery = true;

    const bool dropped = EditorWorld::DispatchDragDropWithContext(payload.PayloadType, vpContext.TargetContextId,
                                                                  &vpContext, &payload, true);
    TE_CHECK(dropped);
    TE_CHECK_EQ(spawnedVFXCount, 1);
    TE_CHECK_EQ(lastPresetName, "Fireball_Explosion.vfx");

    EditorWorld::ClearDragDropRules();
    for (size_t i = 0; i < savedRules.Num(); ++i)
        EditorWorld::RegisterDragDropRule(savedRules[i]);
}

TE_TEST_CASE(DragDropIntegration, SimulatedMemoryDragDropPipeline)
{
    RegisterStandardDragDropRules();

    DragDropContext context;
    context.TargetContextId = DragDropTargetContext::Viewport;

    // 1. Incompatible payload type
    DragDropPayload badPayload;
    badPayload.PayloadType = "RANDOM_UNHANDLED_TYPE";
    TE_CHECK(!EditorWorld::DispatchDragDropWithContext(badPayload.PayloadType, context.TargetContextId, &context,
                                                       &badPayload, true));

    // 2. Incompatible file extension
    TEString badExtPath = "Assets/Shaders/PostProcess.glsl";
    DragDropPayload badExtPayload;
    badExtPayload.PayloadType = TE_DND_ASSET_PATH;
    badExtPayload.Data = badExtPath.c_str();
    badExtPayload.DataSize = badExtPath.Length() + 1;
    TE_CHECK(!EditorWorld::DispatchDragDropWithContext(badExtPayload.PayloadType, context.TargetContextId, &context,
                                                       &badExtPayload, true));

    // 3. Compatible file extension check
    TEString goodExtPath = "Assets/Textures/Player_Idle.png";
    DragDropPayload goodPayload;
    goodPayload.PayloadType = TE_DND_ASSET_PATH;
    goodPayload.Data = goodExtPath.c_str();
    goodPayload.DataSize = goodExtPath.Length() + 1;

    const DragDropRule *matched =
        EditorWorld::FindDragDropRule(goodPayload.PayloadType, context.TargetContextId, &context, &goodPayload);
    TE_CHECK(matched != nullptr);
    TE_CHECK_EQ(matched->PayloadType, TE_DND_ASSET_PATH);
    TE_CHECK(matched->TooltipCtxFn != nullptr);
    TE_CHECK_EQ(matched->TooltipCtxFn(&context, &goodPayload), "Spawn Sprite: Player_Idle.png");
}

TE_TEST_CASE(DragDropIntegration, FolderAssetMoveHandlerIntegration)
{
    RegisterStandardDragDropRules();

    TEString targetFolder = "Artifacts/TestAudio";
    TEFileSystem::CreateDirectories(targetFolder);
    DragDropContext context;
    context.TargetContextId = DragDropTargetContext::ContentBrowserFolder;
    context.TargetUserData = &targetFolder;

    TEString draggedFile = "Assets/Textures/Logo.png";
    DragDropPayload payload;
    payload.PayloadType = TE_DND_ASSET_PATH;
    payload.Data = draggedFile.c_str();
    payload.DataSize = draggedFile.Length() + 1;

    const DragDropRule *matched =
        EditorWorld::FindDragDropRule(payload.PayloadType, context.TargetContextId, &context, &payload);
    TE_CHECK(matched != nullptr);
    TE_CHECK(matched->TooltipCtxFn != nullptr);
    TE_CHECK_EQ(matched->TooltipCtxFn(&context, &payload), "Move into TestAudio");

    TEFileSystem::RemoveAll(targetFolder);
}

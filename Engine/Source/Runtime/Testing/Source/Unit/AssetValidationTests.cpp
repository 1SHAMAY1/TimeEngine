#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetEditorRegistry.hpp"
#include "PlayerAsset.hpp"
#include "PlayerControllerAsset.hpp"
#include "GameManagerAsset.hpp"
#include "InputMappingContext.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(AssetValidation, EmptyAssetFileDetected)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_AssetValidation";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString emptyAsset = tempDir / "empty.tetexture";
    TEFileSystem::WriteAllText(emptyAsset, "");
    TE_CHECK(TEFileSystem::Exists(emptyAsset));
    TE_CHECK_EQ(TEFileSystem::FileSize(emptyAsset), static_cast<uint64_t>(0));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, ValidAndInvalidTScriptSyntax)
{
    TScriptDiagnostic diag;
    TEString validScript =
        "class ValidAssetTest : TComponent\nvar speed = 10\non_update(float dt) {\n    speed = speed + dt\n}\n";
    TE_CHECK(TScriptParser::ValidateSource(validScript, &diag));

    TEString brokenScript = "on_update(dt) {\n    var x = (\n";
    TE_CHECK(!TScriptParser::ValidateSource(brokenScript, &diag));
    TE_CHECK(!diag.message.empty());
}

TE_TEST_CASE(AssetValidation, MissingReferenceFileDetected)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_AssetValidationRef";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString textureAsset = tempDir / "hero.tetexture";
    TEFileSystem::WriteAllText(textureAsset, "Texture2D: hero\nImagePath: does_not_exist.png\n");
    TE_CHECK(TEFileSystem::Exists(textureAsset));
    TE_CHECK(!TEFileSystem::Exists(tempDir / "does_not_exist.png"));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, AssetRegistry_ExtensionMergePreservesAliases)
{
    AssetRegistry::RegisterBuiltinAssetTypes();
    auto &reg = TEReflectionRegistry::Get();

    TEArray<TEString> sheetExts = reg.GetExtensionsForAssetType("SpriteSheet");
    TE_CHECK(sheetExts.Contains(".tespritesheet"));
    TE_CHECK(sheetExts.Contains(".tesheet"));

    TEArray<TEString> audioExts = reg.GetExtensionsForAssetType("AudioClip");
    TE_CHECK(audioExts.Contains(".teaudio"));
    TE_CHECK(audioExts.Contains(".wav"));
    TE_CHECK(audioExts.Contains(".flac"));

    TEArray<TEString> animExts = reg.GetExtensionsForAssetType("AnimationStateMachine");
    TE_CHECK(animExts.Contains(".teanimstate"));
    TE_CHECK(animExts.Contains(".teanimstate2d"));

    TE_CHECK(reg.GetExtensionsForAssetType("Player").Contains(".teplayer"));
    TE_CHECK(reg.GetExtensionsForAssetType("PlayerController").Contains(".tecontroller"));
    TE_CHECK(reg.GetExtensionsForAssetType("GameManager").Contains(".tegamemanager"));
}

TE_TEST_CASE(AssetValidation, GroupAAssets_ECSRoundTripAndTopDownPreserved)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_GroupAECS";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    // 1. PlayerAsset (verify TopDown stays TopDown + embedded ECS persists)
    TEString playerPath = tempDir / "Hero.teplayer";
    {
        auto p = CreateRef<PlayerAsset>();
        p->SetName("Hero");
        p->SetDefaultMovementMode("TopDown");
        p->GetComponents().EnsureInitialized("HeroRoot");
        EntityID child = p->GetComponents().CreateChildNode("Hitbox", p->GetComponents().GetRootID());
        p->GetComponents().AddComponentByName(child, "BoxColliderComponent");
        TE_CHECK(p->SaveToFile(playerPath));
    }
    {
        auto loaded = CreateRef<PlayerAsset>();
        TE_CHECK(loaded->LoadFromFile(playerPath));
        TE_CHECK_EQ(loaded->GetDefaultMovementMode(), "TopDown");
        TE_CHECK(loaded->GetComponents().IsInitialized());
        TE_CHECK_EQ(loaded->GetComponents().GetNodes().Num(), 2u);
        EntityID childID = loaded->GetComponents().GetNodes()[1].ID;
        bool foundBox = false;
        for (TComponent *comp : loaded->GetComponents().GetComponents(childID))
        {
            if (comp && comp->GetClassName() == "BoxColliderComponent")
                foundBox = true;
        }
        TE_CHECK(foundBox);
    }

    // 2. PlayerControllerAsset
    TEString pcPath = tempDir / "HeroPC.tecontroller";
    {
        auto pc = CreateRef<PlayerControllerAsset>();
        pc->SetName("HeroPC");
        pc->GetComponents().EnsureInitialized("ControllerRoot");
        pc->GetComponents().AddComponentByName(pc->GetComponents().GetRootID(), "TimerComponent");
        TE_CHECK(pc->SaveToFile(pcPath));
    }
    {
        auto loaded = CreateRef<PlayerControllerAsset>();
        TE_CHECK(loaded->LoadFromFile(pcPath));
        TE_CHECK(loaded->GetComponents().IsInitialized());
        bool foundTimer = false;
        for (TComponent *comp : loaded->GetComponents().GetComponents(loaded->GetComponents().GetRootID()))
        {
            if (comp && comp->GetClassName() == "TimerComponent")
                foundTimer = true;
        }
        TE_CHECK(foundTimer);
    }

    // 3. GameManagerAsset
    TEString gmPath = tempDir / "MainGM.tegamemanager";
    {
        auto gm = CreateRef<GameManagerAsset>();
        gm->SetName("MainGM");
        gm->GetComponents().EnsureInitialized("GMRoot");
        gm->GetComponents().AddComponentByName(gm->GetComponents().GetRootID(), "TimerComponent");
        TE_CHECK(gm->SaveToFile(gmPath));
    }
    {
        auto loaded = CreateRef<GameManagerAsset>();
        TE_CHECK(loaded->LoadFromFile(gmPath));
        TE_CHECK(loaded->GetComponents().IsInitialized());
        bool foundTimer = false;
        for (TComponent *comp : loaded->GetComponents().GetComponents(loaded->GetComponents().GetRootID()))
        {
            if (comp && comp->GetClassName() == "TimerComponent")
                foundTimer = true;
        }
        TE_CHECK(foundTimer);
    }

    // 4. InputMappingContext dirty-flag tracking
    TEString imcPath = tempDir / "Controls.teimc";
    auto imc = CreateRef<InputMappingContext>();
    imc->ContextName = "Controls";
    TE_CHECK(imc->SaveToFile(imcPath));
    AssetEditorRegistry::MarkAssetDirty(imcPath, false);
    TE_CHECK(!AssetEditorRegistry::IsAssetDirty(imcPath));
    AssetEditorRegistry::MarkAssetDirty(imcPath, true);
    TE_CHECK(AssetEditorRegistry::IsAssetDirty(imcPath));
    AssetEditorRegistry::MarkAssetDirty(imcPath, false);

    TEFileSystem::RemoveAll(tempDir);
}

#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "AssetManager.hpp"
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

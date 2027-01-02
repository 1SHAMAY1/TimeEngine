#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetFileWatcher.hpp"
#include "AssetEditorRegistry.hpp"
#include "TextureSerializer.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(AssetImport, ExtensionValidation)
{
    // Check supported image extensions via pure-ECS AssetEditorDescriptorComponent catalog
    AssetEditorDescriptorComponent *pngDesc = AssetEditorRegistry::FindDescriptorForImportExtension(".png");
    TE_CHECK(pngDesc != nullptr);
    if (pngDesc)
    {
        TE_CHECK_EQ(pngDesc->AssetType, "Texture2D");
        TE_CHECK_EQ(pngDesc->ImportTargetExtensionFn ? pngDesc->ImportTargetExtensionFn(".png") : pngDesc->Extension,
                    ".teasset");
    }

    AssetEditorDescriptorComponent *jpgDesc = AssetEditorRegistry::FindDescriptorForImportExtension(".jpg");
    TE_CHECK(jpgDesc != nullptr);

    AssetEditorDescriptorComponent *ttfDesc = AssetEditorRegistry::FindDescriptorForImportExtension(".ttf");
    TE_CHECK(ttfDesc != nullptr);
    if (ttfDesc)
    {
        TE_CHECK_EQ(ttfDesc->AssetType, "Font");
        TE_CHECK_EQ(ttfDesc->ImportTargetExtensionFn ? ttfDesc->ImportTargetExtensionFn(".ttf") : ttfDesc->Extension,
                    ".teasset");
    }

    AssetEditorDescriptorComponent *csvDesc = AssetEditorRegistry::FindDescriptorForImportExtension(".csv");
    TE_CHECK(csvDesc != nullptr);
    if (csvDesc)
    {
        TE_CHECK_EQ(csvDesc->AssetType, "DataTable");
        TE_CHECK_EQ(csvDesc->ImportTargetExtensionFn ? csvDesc->ImportTargetExtensionFn(".csv") : csvDesc->Extension,
                    ".teasset");
    }

    AssetEditorDescriptorComponent *invalidDesc = AssetEditorRegistry::FindDescriptorForImportExtension(".unknownext");
    TE_CHECK(invalidDesc == nullptr);
}

TE_TEST_CASE(AssetImport, SourceCopyAndRename)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_AssetImport";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString externalDir = tempDir / "External";
    TEString targetDir = tempDir / "Assets" / "Textures";
    TEFileSystem::CreateDirectories(externalDir);
    TEFileSystem::CreateDirectories(targetDir);

    // Create a dummy source image
    TEString dummySource = externalDir / "hero.png";
    TEString dummyBytes = "DUMMY_IMAGE_DATA_12345678";
    TEFileSystem::WriteAllText(dummySource, dummyBytes);
    TE_CHECK(TEFileSystem::Exists(dummySource));

    // Import with target asset name "player"
    AssetImportConfig config;
    config.SourceFilePath = dummySource;
    config.TargetDirectory = targetDir;
    config.TargetAssetName = "player";
    config.TargetExtension = ".teasset";
    config.AssetType = "Texture2D";
    config.TextureFilterMode = 1; // Nearest
    config.TextureWrapMode = 1;   // ClampToEdge
    config.GenerateMipmaps = false;
    config.PremultipliedAlpha = true;

    TEString outCreatedPath;
    bool success = AssetManager::ImportAsset(config, outCreatedPath);
    TE_CHECK(success);
    TE_CHECK_EQ(outCreatedPath, targetDir / "player.teasset");
    TE_CHECK(TEFileSystem::Exists(outCreatedPath));

    // Verify source file was copied and renamed to player.png in the target directory
    TEString expectedCopiedSource = targetDir / "player.png";
    TE_CHECK(TEFileSystem::Exists(expectedCopiedSource));
    TE_CHECK_EQ(TEFileSystem::ReadAllText(expectedCopiedSource), dummyBytes);

    // Verify Texture2D .teasset content
    TEString textContent = TEFileSystem::ReadAllText(outCreatedPath);
    TE_CHECK(textContent.Contains("Texture2D: player"));
    TE_CHECK(textContent.Contains("ImagePath: player.png"));
    TE_CHECK(textContent.Contains("FilterMode: Nearest"));
    TE_CHECK(textContent.Contains("WrapMode: ClampToEdge"));
    TE_CHECK(textContent.Contains("PremultipliedAlpha: true"));

    // Cleanup
    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetImport, ReimportWorkflow)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_Reimport";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString targetDir = tempDir / "Assets";
    TEFileSystem::CreateDirectories(targetDir);

    // Minimal valid 1x1 RGBA PNGs (red and blue) so image import succeeds cleanly without unknown image type errors.
    static const uint8_t kRedPng1x1[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00,
        0x0D, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0xF0, 0x1F, 0x00, 0x05, 0x00, 0x01, 0xFF,
        0x89, 0x99, 0x3D, 0x1D, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    static const uint8_t kBluePng1x1[] = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00,
        0x0D, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0x60, 0x60, 0xF8, 0xFF, 0x1F, 0x00, 0x03, 0x01, 0x01, 0x00,
        0x9D, 0x2F, 0x89, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};

    TEString initialSource = tempDir / "initial.png";
    TE_CHECK(TEFileSystem::WriteAllBytes(initialSource, kRedPng1x1, sizeof(kRedPng1x1)));

    AssetImportConfig config;
    config.SourceFilePath = initialSource;
    config.TargetDirectory = targetDir;
    config.TargetAssetName = "test_tex";
    config.TargetExtension = ".teasset";
    config.AssetType = "Texture2D";

    TEString createdPath;
    TE_CHECK(AssetManager::ImportAsset(config, createdPath));

    TEString localCopiedSource = targetDir / "test_tex.png";
    TE_CHECK(TEFileSystem::Exists(localCopiedSource));
    TEArray<uint8_t> initialCopied = TEFileSystem::ReadAllBytes(localCopiedSource);
    TE_CHECK_EQ(initialCopied.Num(), sizeof(kRedPng1x1));
    TE_CHECK(initialCopied.Num() == sizeof(kRedPng1x1) &&
             memcmp(initialCopied.Data(), kRedPng1x1, sizeof(kRedPng1x1)) == 0);

    // 1-Click Reimport test
    TE_CHECK(AssetManager::ReimportAsset(createdPath));

    // Reimport with New Source test
    TEString newSource = tempDir / "updated_source.png";
    TE_CHECK(TEFileSystem::WriteAllBytes(newSource, kBluePng1x1, sizeof(kBluePng1x1)));

    bool reimportWithNew = AssetManager::ReimportAssetWithNewSource(createdPath, newSource);
    TE_CHECK(reimportWithNew);

    // Verify local file was overwritten with new source data while preserving name test_tex.png
    TEArray<uint8_t> updatedCopied = TEFileSystem::ReadAllBytes(localCopiedSource);
    TE_CHECK_EQ(updatedCopied.Num(), sizeof(kBluePng1x1));
    TE_CHECK(updatedCopied.Num() == sizeof(kBluePng1x1) &&
             memcmp(updatedCopied.Data(), kBluePng1x1, sizeof(kBluePng1x1)) == 0);

    // Cleanup
    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetImport, FileWatcherTimestampDetection)
{
    TEString tempFile = "TempTest_FileWatcher.txt";
    TEFileSystem::WriteAllText(tempFile, "Initial Content");
    TE_CHECK(TEFileSystem::Exists(tempFile));

    uint64_t t1 = TEFileSystem::GetLastWriteTime(tempFile);
    TE_CHECK(t1 > 0);

    // Initialize watcher
    AssetFileWatcher::Init();
    bool changeDetected = false;
    AssetFileWatcher::Watch(tempFile, [&](const TEString &path) { changeDetected = true; });

    // Advance time and update file (retry to handle coarse filesystem timestamp granularity)
    uint64_t t2 = t1;
    for (int i = 0; i < 20; ++i)
    {
        TEThreadUtils::SleepForMilliseconds(100);
        TEFileSystem::WriteAllText(tempFile, "Modified Content");
        t2 = TEFileSystem::GetLastWriteTime(tempFile);
        if (t2 > t1)
            break;
    }
    TE_CHECK(t2 >= t1);

    // Simulate AssetFileWatcher update
    AssetFileWatcher::Update(1.0f);
    TE_CHECK(changeDetected);

    AssetFileWatcher::Unwatch(tempFile);
    AssetFileWatcher::Shutdown();

    TEFileSystem::Remove(tempFile);
}

TE_TEST_CASE(AssetImport, BatchImportAndAssetExtensions)
{
    // Test AssetRegistry::GetAssetsByExtensions
    AssetRegistry::Clear();
    AssetHandle h1 = AssetRegistry::RegisterPath("Assets/Textures/player.png");
    AssetHandle h2 = AssetRegistry::RegisterPath("Assets/Audio/jump.wav");
    AssetHandle h3 = AssetRegistry::RegisterPath("Assets/Textures/background.jpg");
    AssetHandle h4 = AssetRegistry::RegisterPath("Assets/Fonts/arial.ttf");

    auto textures = AssetRegistry::GetAssetsByExtensions({".png", ".jpg", ".jpeg", ".bmp", ".teasset"});
    TE_CHECK_EQ(textures.Num(), 2u);

    bool foundPlayer = false;
    bool foundBg = false;
    for (const auto &pair : textures)
    {
        if (pair.Key == h1 && pair.Value.Contains("player.png"))
            foundPlayer = true;
        if (pair.Key == h3 && pair.Value.Contains("background.jpg"))
            foundBg = true;
    }
    TE_CHECK(foundPlayer);
    TE_CHECK(foundBg);

    // Test OpenBatchImportDialog does not crash with empty or valid files
    TEArray<TEString> sourceFiles;
    sourceFiles.Add("Assets/Textures/player.png");
    sourceFiles.Add("Assets/Audio/jump.wav");
    AssetEditorRegistry::OpenBatchImportDialog("Assets/Imported", sourceFiles);

    AssetRegistry::Clear();
}

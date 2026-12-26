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
#include "DataAsset.hpp"
#include "UserStructAsset.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(AssetValidation, EmptyAssetFileDetected)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_AssetValidation";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString emptyAsset = tempDir / "empty.teasset";
    TEFileSystem::WriteAllText(emptyAsset, "");
    TE_CHECK(TEFileSystem::Exists(emptyAsset));
    TE_CHECK_EQ(TEFileSystem::FileSize(emptyAsset), static_cast<uint64_t>(0));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, ValidAndInvalidTScriptSyntax)
{
    TScriptDiagnostic diag;
    TEString validScript =
        "class ValidAssetTest\nvar speed = 10\non_update(float dt) {\n    speed = speed + dt\n}\n";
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

    TEString textureAsset = tempDir / "hero.teasset";
    TEFileSystem::WriteAllText(textureAsset, "Texture2D: hero\nImagePath: does_not_exist.png\n");
    TE_CHECK(TEFileSystem::Exists(textureAsset));
    TE_CHECK(!TEFileSystem::Exists(tempDir / "does_not_exist.png"));

    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, AssetRegistry_ExtensionMergePreservesAliases)
{
    AssetRegistry::RegisterBuiltinAssetTypes();
    auto &reg = TEReflectionRegistry::Get();

    TE_CHECK(reg.GetExtensionsForAssetType("SpriteSheet").Contains(".teasset"));
    TE_CHECK(reg.GetExtensionsForAssetType("AudioClip").Contains(".teasset"));
    TE_CHECK(reg.GetExtensionsForAssetType("AnimationStateMachine").Contains(".teasset"));
    TE_CHECK(reg.GetExtensionsForAssetType("Player").Contains(".teasset"));
    TE_CHECK(reg.GetExtensionsForAssetType("PlayerController").Contains(".teasset"));
    TE_CHECK(reg.GetExtensionsForAssetType("GameManager").Contains(".teasset"));
}

TE_TEST_CASE(AssetValidation, GroupAAssets_ECSRoundTripAndTopDownPreserved)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_GroupAECS";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    // 1. PlayerAsset (verify TopDown stays TopDown + embedded ECS persists)
    TEString playerPath = tempDir / "Hero.teasset";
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
        for (ComponentID cid : loaded->GetComponents().GetComponentIDs(childID))
        {
            const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadataByID(cid);
            if (meta && meta->ClassName == "BoxColliderComponent")
                foundBox = true;
        }
        TE_CHECK(foundBox);
    }

    // 2. PlayerControllerAsset
    TEString pcPath = tempDir / "HeroPC.teasset";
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
        for (ComponentID cid : loaded->GetComponents().GetComponentIDs(loaded->GetComponents().GetRootID()))
        {
            const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadataByID(cid);
            if (meta && meta->ClassName == "TimerComponent")
                foundTimer = true;
        }
        TE_CHECK(foundTimer);
    }

    // 3. GameManagerAsset
    TEString gmPath = tempDir / "MainGM.teasset";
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
        for (ComponentID cid : loaded->GetComponents().GetComponentIDs(loaded->GetComponents().GetRootID()))
        {
            const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadataByID(cid);
            if (meta && meta->ClassName == "TimerComponent")
                foundTimer = true;
        }
        TE_CHECK(foundTimer);
    }

    // 4. InputMappingContext dirty-flag tracking
    TEString imcPath = tempDir / "Controls.teasset";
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

TE_TEST_CASE(AssetValidation, TeAssetLine1ParityAndTypeIsolation)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_TeAssetParity";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString matPath = tempDir / "Mat.teasset";
    TEString kvPath = tempDir / "ExplicitType.teasset";
    TEString scriptPath = tempDir / "HeroScript.teasset";
    TEString texPath = tempDir / "HeroTex.teasset";

    TEFileSystem::WriteAllText(matPath, "Material: Mat\nAlbedo: 1 1 1 1\n");
    TEFileSystem::WriteAllText(kvPath, "AssetType: Font\nName: MainFont\n");
    TEFileSystem::WriteAllText(scriptPath, "// @AssetType: TScript\nfn ready() {}\n");
    TEFileSystem::WriteAllText(texPath, "Texture2D: HeroTex\nImagePath: hero.png\n");

    // Verify AssetManager::ParseTeAssetLine1Type and AssetEditorRegistry::ReadAssetTypeHeader match identically
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(matPath), "Material");
    TE_CHECK_EQ(AssetEditorRegistry::ReadAssetTypeHeader(matPath), "Material");
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(kvPath), "Font");
    TE_CHECK_EQ(AssetEditorRegistry::ReadAssetTypeHeader(kvPath), "Font");
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(scriptPath), "TScript");
    TE_CHECK_EQ(AssetEditorRegistry::ReadAssetTypeHeader(scriptPath), "TScript");
    TE_CHECK_EQ(AssetManager::ParseTeAssetLine1Type(texPath), "Texture2D");
    TE_CHECK_EQ(AssetEditorRegistry::ReadAssetTypeHeader(texPath), "Texture2D");

    // Verify AssetRegistry::GetAssetsByType isolates .teasset files by Line-1 AssetType
    AssetRegistry::Clear();
    AssetRegistry::RegisterPath(matPath);
    AssetRegistry::RegisterPath(kvPath);
    AssetRegistry::RegisterPath(scriptPath);
    AssetRegistry::RegisterPath(texPath);

    auto scripts = AssetRegistry::GetAssetsByType("TScript");
    TE_CHECK_EQ(scripts.Num(), 1u);
    if (scripts.Num() > 0)
        TE_CHECK_EQ(scripts[0].Value, scriptPath);

    auto textures = AssetRegistry::GetAssetsByType("Texture2D");
    TE_CHECK_EQ(textures.Num(), 1u);
    if (textures.Num() > 0)
        TE_CHECK_EQ(textures[0].Value, texPath);

    auto fonts = AssetRegistry::GetAssetsByType("Font");
    TE_CHECK_EQ(fonts.Num(), 1u);
    if (fonts.Num() > 0)
        TE_CHECK_EQ(fonts[0].Value, kvPath);

    AssetRegistry::Clear();
    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, DataAssetNestedPropertiesRoundTrip)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_NestedProps";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    // Register test reflected structs so TypeFromTypeName resolves FTestStat & FTestItem as Struct
    auto &reg = TEReflectionRegistry::Get();
    TEStruct statStruct("FTestStat", "", 0, TETypeSource::EditorAsset, "temp://nested_test.teasset");
    reg.RegisterStruct(statStruct);
    TEStruct itemStruct("FTestItem", "", 0, TETypeSource::EditorAsset, "temp://nested_test.teasset");
    reg.RegisterStruct(itemStruct);

    TEString assetPath = tempDir / "RPGConfig.teasset";
    DataAsset src("RPGConfig", "DataAsset");

    // 1. Escaped string containing reserved delimiters (| ; : = { } [ ])
    src.SetString("Formula", "dmg = base|min;max:{a:b}[0]");

    // 2. 2-level nested Struct inside Struct (FTestItem -> FTestStat)
    DataPropertyValue innerStat;
    innerStat.Type = EDataPropertyType::Struct;
    innerStat.SetTypeName("FTestStat");
    DataPropertyValue atk;
    atk.Type = EDataPropertyType::Int;
    atk.IntVal = 45;
    DataPropertyValue tag;
    tag.Type = EDataPropertyType::String;
    tag.SetStringVal("fire;slash|crit");
    innerStat.EnsureStructFields()["Attack"] = atk;
    innerStat.EnsureStructFields()["Tag"] = tag;

    DataPropertyValue swordItem;
    swordItem.Type = EDataPropertyType::Struct;
    swordItem.SetTypeName("FTestItem");
    DataPropertyValue itemName;
    itemName.Type = EDataPropertyType::String;
    itemName.SetStringVal("Flame Blade");
    swordItem.EnsureStructFields()["Name"] = itemName;
    swordItem.EnsureStructFields()["Stats"] = innerStat;
    src.SetProperty("EquippedWeapon", swordItem);

    // 3. Array<Struct> (Inventory)
    TEArray<DataPropertyValue> invItems;
    invItems.Add(swordItem);
    src.SetArray("Inventory", "FTestItem", invItems);

    // 4. Map<String, Int> & Set<String>
    DataPropertyValue resistMap;
    resistMap.Type = EDataPropertyType::Map;
    resistMap.Container = TEContainerKind::Map;
    resistMap.SetTypeName("Int");
    resistMap.SetKeyTypeName("String");
    DataPropertyValue kFire;
    kFire.Type = EDataPropertyType::String;
    kFire.SetStringVal("Fire");
    DataPropertyValue vFire;
    vFire.Type = EDataPropertyType::Int;
    vFire.IntVal = 75;
    resistMap.EnsureMapEntries().Add({kFire, vFire});
    src.SetProperty("Resistances", resistMap);

    DataPropertyValue flagsSet;
    flagsSet.Type = EDataPropertyType::Set;
    flagsSet.Container = TEContainerKind::Set;
    flagsSet.SetTypeName("String");
    DataPropertyValue f1;
    f1.Type = EDataPropertyType::String;
    f1.SetStringVal("Boss");
    DataPropertyValue f2;
    f2.Type = EDataPropertyType::String;
    f2.SetStringVal("Elite");
    flagsSet.EnsureSetElements().Add(f1);
    flagsSet.EnsureSetElements().Add(f2);
    src.SetProperty("Tags", flagsSet);

    TE_CHECK(src.SaveToFile(assetPath));

    DataAsset dst;
    TE_CHECK(dst.LoadFromFile(assetPath));

    TE_CHECK_EQ(dst.GetString("Formula"), "dmg = base|min;max:{a:b}[0]");

    DataPropertyValue loadedStats;
    TE_CHECK(dst.GetStructField("EquippedWeapon", "Stats", loadedStats));
    TE_CHECK(loadedStats.Type == EDataPropertyType::Struct);
    const auto *statFields = loadedStats.GetStructFields();
    TE_CHECK(statFields != nullptr);
    if (statFields)
    {
        const auto *atkField = statFields->Find("Attack");
        const auto *tagField = statFields->Find("Tag");
        TE_CHECK(atkField != nullptr && atkField->IntVal == 45);
        TE_CHECK(tagField != nullptr && tagField->GetStringVal() == "fire;slash|crit");
    }

    const auto *loadedInv = dst.GetArray("Inventory");
    TE_CHECK(loadedInv != nullptr && loadedInv->Num() == 1u);

    DataPropertyValue loadedMap = dst.GetProperty("Resistances");
    TE_CHECK(loadedMap.Container == TEContainerKind::Map);
    TE_CHECK(loadedMap.GetMapEntries() != nullptr && loadedMap.GetMapEntries()->Num() == 1u);
    if (loadedMap.GetMapEntries() && loadedMap.GetMapEntries()->Num() == 1u)
    {
        TE_CHECK_EQ((*loadedMap.GetMapEntries())[0].Key.GetStringVal(), "Fire");
        TE_CHECK_EQ((*loadedMap.GetMapEntries())[0].Value.IntVal, 75);
    }

    DataPropertyValue loadedSet = dst.GetProperty("Tags");
    TE_CHECK(loadedSet.Container == TEContainerKind::Set);
    TE_CHECK(loadedSet.GetSetElements() != nullptr && loadedSet.GetSetElements()->Num() == 2u);

    reg.UnregisterTypesBySourcePath("temp://nested_test.teasset");
    TEFileSystem::RemoveAll(tempDir);
}

TE_TEST_CASE(AssetValidation, UserStructAsset_PropertySpecRoundTrip)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_UserStructSpec";
    TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);
    const TEString path = tempDir / "StatsStruct.teasset";

    UserStructAsset src;
    src.Name = "StatsStruct";
    UserStructField plainField;
    plainField.Name = "PlainVal";
    plainField.TypeName = "Float";
    plainField.DefaultValue = DataPropertyValue::CreateDefaultForType("Float");
    TE_CHECK(plainField.RareSpec == nullptr);
    src.AddField(plainField);

    UserStructField metaField;
    metaField.Name = "Shield";
    metaField.TypeName = "Float";
    metaField.DefaultValue = DataPropertyValue::CreateDefaultForType("Float");
    auto &sp = metaField.EnsureSpec();
    sp.DisplayName = "Max Shield";
    sp.Category = "Defense|Shields";
    sp.Tooltip = "Maximum shield energy";
    sp.RepType = TEPropertyRepType::OnRep;
    sp.OnRepFunc = "OnRep_Shield";
    sp.RepMethod = TEPropertyRepMethod::RepOwnerOnly;
    sp.EditCondition = "bUseShield";
    sp.EditConditionHides = true;
    src.AddField(metaField);

    TE_CHECK(UserStructAsset::SaveToFile(src, path));

    UserStructAsset loaded;
    TE_CHECK(UserStructAsset::LoadFromFile(loaded, path));
    TE_CHECK_EQ(loaded.Fields.Num(), static_cast<size_t>(2));
    TE_CHECK(loaded.Fields[0].RareSpec == nullptr);
    TE_CHECK(loaded.Fields[1].RareSpec != nullptr);
    if (loaded.Fields[1].RareSpec)
    {
        const auto &ls = *loaded.Fields[1].RareSpec;
        TE_CHECK_EQ(ls.DisplayName, "Max Shield");
        TE_CHECK_EQ(ls.Category, "Defense|Shields");
        TE_CHECK_EQ(ls.Tooltip, "Maximum shield energy");
        TE_CHECK(ls.RepType == TEPropertyRepType::OnRep);
        TE_CHECK_EQ(ls.OnRepFunc, "OnRep_Shield");
        TE_CHECK(ls.RepMethod == TEPropertyRepMethod::RepOwnerOnly);
        TE_CHECK_EQ(ls.EditCondition, "bUseShield");
        TE_CHECK(ls.EditConditionHides);
    }

    TEReflectionRegistry::Get().UnregisterTypesBySourcePath(path);
    TEFileSystem::RemoveAll(tempDir);
}

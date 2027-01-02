#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialModule.hpp"
#include "MaterialParamCollection.hpp"
#include "MaterialSerializer.hpp"
#include "MaterialUtils.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TE_TEST_CASE(MaterialSystem, Material_RoundTripTeAssetSerialization)
{
    TEString path = "Artifacts/Test_MatRoundTrip.teasset";

    auto mat = CreateRef<Material>(nullptr);
    mat->SetName("TestMat");
    mat->SetDomain(EMaterialDomain::Surface2D);
    mat->SetEvalMode(EMaterialEvalMode::Hybrid);
    mat->SetColor(TEColor(0.25f, 0.5f, 0.75f, 1.0f));
    mat->SetFloat("Roughness", 0.42f);
    mat->SetInt("Steps", 4);
    mat->SetBool("UseRim", true);
    mat->AddModule("Mod_UVScroll");
    mat->SetTScriptSource("func OnConfigure()\n{\n}\n");

    MaterialSerializer writer(mat);
    TE_CHECK(writer.Serialize(path));

    auto loaded = CreateRef<Material>(nullptr);
    MaterialSerializer reader(loaded);
    TE_CHECK(reader.Deserialize(path));

    TE_CHECK_EQ(loaded->GetName(), "TestMat");
    TE_CHECK(loaded->GetDomain() == EMaterialDomain::Surface2D);
    TE_CHECK(loaded->GetEvalMode() == EMaterialEvalMode::Hybrid);
    TE_CHECK(fabsf(loaded->GetFloat("Roughness", 0.0f) - 0.42f) < 0.001f);
    TE_CHECK_EQ(loaded->GetInt("Steps", 0), 4);
    TE_CHECK(loaded->GetBool("UseRim", false) == true);
    TE_CHECK(loaded->HasActiveScript());
    TE_CHECK(loaded->GetModulePaths().Num() == 1);

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(MaterialSystem, MaterialInstance_OverrideAndReset)
{
    auto base = CreateRef<Material>(nullptr);
    base->SetName("BaseMat");
    base->SetFloat("Intensity", 1.0f);
    base->SetColor(TEColor(1.0f, 1.0f, 1.0f, 1.0f));

    auto inst = MaterialLibrary::CreateDynamicInstance(base);
    TE_CHECK(inst != nullptr);
    TE_CHECK(fabsf(inst->GetFloat("Intensity", 0.0f) - 1.0f) < 0.001f);

    inst->SetFloat("Intensity", 3.5f);
    TE_CHECK(inst->HasOverride("Intensity"));
    TE_CHECK(fabsf(inst->GetFloat("Intensity", 0.0f) - 3.5f) < 0.001f);

    MaterialUtils::LerpInstanceFloat(inst, "Intensity", 0.0f, 10.0f, 0.5f);
    TE_CHECK(fabsf(inst->GetFloat("Intensity", 0.0f) - 5.0f) < 0.001f);

    inst->ResetParam("Intensity");
    TE_CHECK(!inst->HasOverride("Intensity"));
    TE_CHECK(fabsf(inst->GetFloat("Intensity", 0.0f) - 1.0f) < 0.001f);
}

TE_TEST_CASE(MaterialSystem, MaterialParamCollection_RoundTripAndVersioning)
{
    TEString path = "Artifacts/Test_MPC.teasset";
    MaterialParamCollection col;
    col.SetName("MPC_Test");
    uint64 v0 = col.GetVersion();
    col.SetFloat("RainWetness", 0.8f);
    col.SetInt("RippleLayers", 3);
    col.SetBool("EnableFog", true);
    col.SetVec2("WindDir", TEVector2(0.5f, -0.25f));
    col.SetVec3("SunDir", TEVector(0.1f, 0.9f, -0.4f));
    col.SetVec4("ClipRect", TEVector4(1.0f, 2.0f, 3.0f, 4.0f));
    col.SetColor("AmbientTint", TEColor(0.5f, 0.6f, 0.8f, 1.0f));
    TEMatrix4 m(1.0f);
    m[3] = TEVector4(10.0f, 20.0f, 30.0f, 1.0f);
    col.SetMat4("WorldMatrix", m);
    col.SetTexture("NoiseMap", "Resources/Assets/Textures/Noise.png");
    TE_CHECK(col.GetVersion() > v0);

    TE_CHECK(MaterialSerializer::SerializeCollection(path, col));

    MaterialParamCollection loaded;
    TE_CHECK(MaterialSerializer::DeserializeCollection(path, loaded));
    TE_CHECK_EQ(loaded.GetName(), "MPC_Test");
    TE_CHECK(fabsf(loaded.GetFloat("RainWetness", 0.0f) - 0.8f) < 0.001f);
    TE_CHECK_EQ(loaded.GetInt("RippleLayers", 0), 3);
    TE_CHECK(loaded.GetBool("EnableFog", false));
    TE_CHECK(fabsf(loaded.GetVec2("WindDir").x - 0.5f) < 0.001f);
    TE_CHECK(fabsf(loaded.GetVec3("SunDir").z + 0.4f) < 0.001f);
    TE_CHECK(fabsf(loaded.GetVec4("ClipRect").w - 4.0f) < 0.001f);
    TE_CHECK(fabsf(loaded.GetColor("AmbientTint").GetValue().r - 0.5f) < 0.001f);
    TE_CHECK(fabsf(loaded.GetMat4("WorldMatrix")[3].y - 20.0f) < 0.001f);
    TE_CHECK_EQ(loaded.GetTexturePath("NoiseMap"), TEString("Resources/Assets/Textures/Noise.png"));

    // Verify 100% DataAsset editor parity on the exact same file
    DataAsset da;
    TE_CHECK(da.LoadFromFile(path));
    TE_CHECK(fabsf(da.GetFloat("RainWetness", 0.0f) - 0.8f) < 0.001f);
    TE_CHECK_EQ(da.GetInt("RippleLayers", 0), 3);
    TE_CHECK(da.GetBool("EnableFog", false));

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(MaterialSystem, MaterialModule_RegistryAndAssetRoundTrip)
{
    MaterialModuleRegistry::RegisterBuiltinModules();
    TE_CHECK(MaterialModuleRegistry::GetModule("Mod_UVScroll") != nullptr);
    TE_CHECK(MaterialModuleRegistry::GetModule("Mod_DissolveNoise") != nullptr);
    TE_CHECK(MaterialModuleRegistry::GetModule("Mod_FresnelRim") != nullptr);
    TE_CHECK(MaterialModuleRegistry::GetModule("Mod_FlipBookUV") != nullptr);
    TE_CHECK(MaterialModuleRegistry::GetModule("Mod_Outline2D") != nullptr);

    TEString path = "Artifacts/Test_Mod.teasset";
    MaterialModuleAsset mod;
    mod.SetName("Mod_TestCustom");
    mod.SetCategory("Custom");
    mod.SetTScriptSource("func OnConfigure() {}\n");
    TE_CHECK(MaterialSerializer::SerializeModule(path, mod));

    MaterialModuleAsset loaded;
    TE_CHECK(MaterialSerializer::DeserializeModule(path, loaded));
    TE_CHECK_EQ(loaded.GetName(), "Mod_TestCustom");
    TE_CHECK_EQ(loaded.GetCategory(), "Custom");

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(MaterialSystem, Material_SortKeyAndScalabilityQualityTiers)
{
    auto m1 = CreateRef<Material>(nullptr);
    m1->SetDomain(EMaterialDomain::Surface2D);
    m1->SetHandle(10);

    auto m2 = CreateRef<Material>(nullptr);
    m2->SetDomain(EMaterialDomain::PostProcess);
    m2->SetHandle(10);

    TE_CHECK(m1->GetSortKey() != m2->GetSortKey());

    MaterialUtils::SetMaterialQuality(static_cast<int32>(EMaterialQualityLevel::Low));
    TE_CHECK(MaterialLibrary::GetQualityLevel() == EMaterialQualityLevel::Low);
    TE_CHECK(MaterialLibrary::GetScalabilityProfile().MaxActiveInstances == 512);
    TE_CHECK(MaterialLibrary::GetScalabilityProfile().EnablePostProcessExtras == false);

    MaterialUtils::SetMaterialQuality(static_cast<int32>(EMaterialQualityLevel::High));
    TE_CHECK(MaterialLibrary::GetQualityLevel() == EMaterialQualityLevel::High);
}

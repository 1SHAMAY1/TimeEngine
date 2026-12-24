#pragma once
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialModule.hpp"
#include "MaterialParamCollection.hpp"

class TE_API MaterialSerializer
{
public:
    MaterialSerializer(const TERef<Material> &material);

    bool Serialize(const TEString &filepath);
    bool Deserialize(const TEString &filepath);

    static bool SerializeInstance(const TEString &filepath, const MaterialInstance &instance);
    static bool DeserializeInstance(const TEString &filepath, MaterialInstance &outInstance);

    static bool SerializeCollection(const TEString &filepath, const MaterialParamCollection &collection);
    static bool DeserializeCollection(const TEString &filepath, MaterialParamCollection &outCollection);

    static bool SerializeModule(const TEString &filepath, const MaterialModuleAsset &moduleAsset);
    static bool DeserializeModule(const TEString &filepath, MaterialModuleAsset &outModule);

    static TEString FormatParamLine(const MaterialParamEntry &p);
    static bool ParseParamLine(const TEString &line, MaterialParamEntry &outParam);

private:
    TERef<Material> m_Material;
};

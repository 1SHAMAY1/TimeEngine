#pragma once

#include "SkeletalDataAsset.hpp"
#include "EngineTypes/TEString.hpp"

class SpineJsonImporter
{
public:
    static TERef<SkeletalDataAsset> ImportFromJsonFile(const TEString &jsonPath, const TEString &atlasPath = "");
    static TERef<SkeletalDataAsset> ImportFromJsonString(const TEString &jsonContent,
                                                         const TEString &name = "SpineCharacter");
};

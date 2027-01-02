#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

// Pure-data Markdown documentation asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API MarkdownAsset
{
    GENERATED_BODY(MarkdownAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewDocument";
    TE_PROPERTY(DisplayName = "Content")
    TEString Content = "";

    static bool LoadFromFile(MarkdownAsset &outAsset, const TEString &path);
    static bool SaveToFile(const MarkdownAsset &asset, const TEString &path);
};

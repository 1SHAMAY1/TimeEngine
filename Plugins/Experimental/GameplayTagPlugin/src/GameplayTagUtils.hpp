#pragma once

#include "PreRequisites.h"
#include "GameplayTag.hpp"
#include "GameplayTagManager.hpp"

TE_CLASS(DisplayName = "Gameplay Tag Utils", Category = "GameplayTag")
class GameplayTagUtils
{
public:
    GENERATED_BODY(GameplayTagUtils)

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static bool MatchesTag(const TEString &tag1, const TEString &tag2)
    {
        return GameplayTag(tag1).MatchesTag(GameplayTag(tag2));
    }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static bool IsValid(const TEString &tag) { return GameplayTag(tag).IsValid(); }

    TE_FUNCTION(Category = "GameplayTag")
    static bool RegisterTag(const TEString &tag, const TEString &desc)
    {
        return GameplayTagManager::Get().RegisterTag(tag, desc).IsValid();
    }

    TE_FUNCTION(Category = "GameplayTag")
    static bool RemoveTag(const TEString &tag) { return GameplayTagManager::Get().RemoveTag(tag); }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static bool IsTagRegistered(const TEString &tag) { return GameplayTagManager::Get().IsTagRegistered(tag); }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static TEString GetParentTag(const TEString &tag) { return GameplayTag(tag).GetParentTag().ToString(); }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static TEString GetLeafName(const TEString &tag) { return GameplayTag(tag).GetLeafName(); }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static TEString GetRootName(const TEString &tag) { return GameplayTag(tag).GetRootName(); }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static TEString GetTagDescription(const TEString &tag)
    {
        return GameplayTagManager::Get().GetTagDescription(GameplayTag(tag));
    }

    TE_FUNCTION(Category = "GameplayTag", Pure)
    static size_t GetRegisteredTagsCount() { return GameplayTagManager::Get().GetTagCount(); }

    TE_FUNCTION(Category = "GameplayTag")
    static void ClearAllTags() { GameplayTagManager::Get().Clear(); }
};

#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEFunction.hpp"

struct EditorMenubarItem
{
    TEString id;
    TEString category; // "File", "Edit", "Window", "Tools", "Help", etc.
    TEString label;
    TEString shortcut;
    int priority = 0;

    TEFunction<bool()> isVisible = nullptr;
    TEFunction<bool()> isChecked = nullptr;
    TEFunction<bool()> isEnabled = nullptr;
    TEFunction<void()> onClick = nullptr;
};

class TE_API EditorMenubarRegistry
{
public:
    static void RegisterItem(const EditorMenubarItem &item);
    static void UnregisterItem(const TEString &id);
    static TEArray<TEString> GetCategories();
    static TEArray<EditorMenubarItem> GetItemsInCategory(const TEString &category);
    static void Clear();
    static void OnTimeGUIRender();
};

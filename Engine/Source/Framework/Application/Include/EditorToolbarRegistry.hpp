#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Texture.hpp"
#include "EngineTypes/TEFunction.hpp"

enum class EditorToolbarAlignment
{
    Left,
    Center,
    Right
};

struct EditorToolbarItem
{
    TEString id;
    TEString label;
    TEString tooltip;
    EditorToolbarAlignment alignment = EditorToolbarAlignment::Center;
    int priority = 0; // Lower numbers render first within alignment group

    TERef<Texture> icon = nullptr;
    float width = 0.0f;

    TEFunction<bool()> isVisible = nullptr;
    TEFunction<bool()> isEnabled = nullptr;
    TEFunction<bool()> isActive = nullptr;
    TEFunction<void()> onClick = nullptr;
    TEFunction<TEString()> getLabel = nullptr;
    TEFunction<TEString()> getTooltip = nullptr;

    // Optional custom TimeGUI render delegate (for combos, sliders, popups)
    TEFunction<void()> onCustomRender = nullptr;

    float GetWidth() const;
};

class TE_API EditorToolbarRegistry
{
public:
    static void RegisterItem(const EditorToolbarItem &item);
    static void UnregisterItem(const TEString &id);
    static TEArray<EditorToolbarItem> GetItems(EditorToolbarAlignment alignment);
    static void Clear();
};

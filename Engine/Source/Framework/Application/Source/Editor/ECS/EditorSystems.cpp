#include "PreRequisites.h"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "Layers/EditorLayer.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "Log.h"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"
#include "PropertyDrawers.hpp"
#include "AssetSystems.hpp"
#include "Time/Instrumentor.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

// =============================================================================
// EditorShortcutSystem (Single Contiguous Pass over EditorWorld Commands)
// =============================================================================
bool EditorShortcutSystem::DispatchKey(KeyCode key, KeyModifier mods, const TEString &activeContext)
{
    auto &commands = EditorWorld::GetCommands();
    for (size_t i = 0; i < commands.Num(); ++i)
    {
        auto &cmd = commands[i];
        if (!cmd.HasShortcut || !cmd.Shortcut.Enabled)
            continue;
        if (cmd.Shortcut.Key != key || cmd.Shortcut.Modifiers != mods)
            continue;
        if (cmd.Shortcut.Context != "Global" && cmd.Shortcut.Context != activeContext)
            continue;
        if (cmd.IsEnabledFn && !cmd.IsEnabledFn())
            continue;
        if (cmd.ExecuteFn)
        {
            cmd.ExecuteFn();
            return true;
        }
    }
    return false;
}

TEString EditorShortcutSystem::FormatChord(const EditorShortcutComponent &sc)
{
    if (sc.Key == 0)
        return "";
    TEString out;
    const uint8_t m = static_cast<uint8_t>(sc.Modifiers);
    if (m & static_cast<uint8_t>(KeyModifier::Ctrl))
        out += "Ctrl+";
    if (m & static_cast<uint8_t>(KeyModifier::Shift))
        out += "Shift+";
    if (m & static_cast<uint8_t>(KeyModifier::Alt))
        out += "Alt+";
    if (sc.Key >= 32 && sc.Key <= 126)
        out.Append(static_cast<char>(sc.Key));
    else
        out += TEString("Key") + TEString::FromInt(static_cast<int>(sc.Key));
    return out;
}

bool EditorShortcutSystem::RebindShortcut(const TEString &commandId, KeyCode key, KeyModifier mods)
{
    auto *cmd = EditorWorld::FindCommand(commandId);
    if (!cmd)
        return false;
    cmd->Shortcut.Key = key;
    cmd->Shortcut.Modifiers = mods;
    cmd->HasShortcut = (key != 0);
    return true;
}

bool EditorShortcutSystem::SaveBindingsToDisk(const TEString &iniPath)
{
    TEString out = "[EditorShortcuts]\n";
    auto &commands = EditorWorld::GetCommands();
    for (size_t i = 0; i < commands.Num(); ++i)
    {
        const auto &cmd = commands[i];
        if (!cmd.HasShortcut)
            continue;
        out += cmd.ID + "=" + TEString::FromInt(static_cast<int>(cmd.Shortcut.Key)) + "," +
               TEString::FromInt(static_cast<int>(static_cast<uint8_t>(cmd.Shortcut.Modifiers))) + "\n";
    }
    return TEFileSystem::WriteAllText(iniPath, out);
}

bool EditorShortcutSystem::LoadBindingsFromDisk(const TEString &iniPath)
{
    if (!TEFileSystem::Exists(iniPath))
        return false;
    TEFileSystem::ForEachLine(
        iniPath,
        [](const TEString &line) -> bool
        {
            if (line.IsEmpty() || line[0] == '[' || line[0] == '#')
                return true;
            const int eq = line.Find("=");
            const int comma = line.Find(",");
            if (eq < 0 || comma < 0 || comma <= eq)
                return true;
            const TEString id = line.Substr(0, static_cast<size_t>(eq));
            const KeyCode key = static_cast<KeyCode>(
                line.Substr(static_cast<size_t>(eq + 1), static_cast<size_t>(comma - eq - 1)).ToInt());
            const KeyModifier mods =
                static_cast<KeyModifier>(static_cast<uint8_t>(line.Substr(static_cast<size_t>(comma + 1)).ToInt()));
            RebindShortcut(id, key, mods);
            return true;
        });
    return true;
}

// =============================================================================
// EditorBarSystem (Menubar, Toolbar, Viewport Overlays from EditorPlacementComponent)
// =============================================================================
struct PlacedCommandRef
{
    EditorCommandComponent *Cmd = nullptr;
    EditorPlacementComponent *Place = nullptr;
};

static void CollectSlotCommandsInto(EEditorSlot slot, TEArray<PlacedCommandRef> &items)
{
    items.Clear();
    bool sorted = true;
    int32_t lastPrio = -2147483647;
    auto &commands = EditorWorld::GetCommands();
    for (size_t i = 0; i < commands.Num(); ++i)
    {
        auto &cmd = commands[i];
        if (cmd.IsVisibleFn && !cmd.IsVisibleFn())
            continue;
        for (size_t p = 0; p < cmd.Placements.Num(); ++p)
        {
            if (cmd.Placements[p].Slot == slot)
            {
                const int32_t prio = cmd.Placements[p].Priority;
                if (prio < lastPrio)
                    sorted = false;
                lastPrio = prio;
                items.Add({&cmd, &cmd.Placements[p]});
            }
        }
    }
    if (!sorted && items.Num() > 1u)
    {
        items.StableSortBy([](const PlacedCommandRef &a, const PlacedCommandRef &b)
                           { return a.Place->Priority < b.Place->Priority; });
    }
}

void EditorBarSystem::RenderMenuBar()
{
    TE_PROFILE_CATEGORY("UI", "EditorBar::MenuBar");
    const float totalW = TimeGUI::GetDisplaySize().x;
    TimeGUI::BeginChromeRegion("##EditorMenuBarChrome", UIRect{0.0f, 0.0f, totalW, 26.0f});
    if (!TimeGUI::BeginMenuBar())
    {
        TimeGUI::EndChromeRegion();
        return;
    }

    static TEArray<PlacedCommandRef> s_MenuItems;
    CollectSlotCommandsInto(EEditorSlot::Menubar, s_MenuItems);
    const TEArray<PlacedCommandRef> &items = s_MenuItems;
    static const char *kStandardOrder[] = {"File", "Edit", "Window", "Tools", "Help"};
    static TEArray<TEString> s_MenuCategories;
    s_MenuCategories.Clear();
    TEArray<TEString> &categories = s_MenuCategories;
    for (size_t s = 0; s < 5; ++s)
    {
        const TEString stdCat(kStandardOrder[s]);
        for (size_t i = 0; i < items.Num(); ++i)
        {
            if (items[i].Cmd->Category == stdCat)
            {
                categories.Add(stdCat);
                break;
            }
        }
    }
    for (size_t i = 0; i < items.Num(); ++i)
    {
        const TEString &cat = items[i].Cmd->Category;
        if (!categories.Contains(cat))
            categories.Add(cat);
    }

    for (size_t c = 0; c < categories.Num(); ++c)
    {
        if (ScopedMenu menu{categories[c]})
        {
            for (size_t i = 0; i < items.Num(); ++i)
            {
                auto *cmd = items[i].Cmd;
                if (cmd->Category != categories[c])
                    continue;
                if (items[i].Place->CustomDrawFn)
                {
                    items[i].Place->CustomDrawFn();
                    continue;
                }
                const bool enabled = !cmd->IsEnabledFn || cmd->IsEnabledFn();
                const bool active = cmd->IsActiveFn && cmd->IsActiveFn();
                const TEString label = cmd->GetLabelFn ? cmd->GetLabelFn() : cmd->Label;
                TEString chord = cmd->ShortcutDisplay;
                if (chord.IsEmpty() && cmd->HasShortcut)
                    chord = EditorShortcutSystem::FormatChord(cmd->Shortcut);
                if (TimeGUI::MenuItem(label, chord, active, enabled) && cmd->ExecuteFn)
                    cmd->ExecuteFn();
            }
        }
    }

    TimeGUI::EndMenuBar();
    TimeGUI::EndChromeRegion();
}

static float EstimatePlacedWidth(const PlacedCommandRef &ref)
{
    if (ref.Place && ref.Place->Width > 0.0f)
        return ref.Place->Width;
    if (ref.Cmd)
    {
        const TEString label = ref.Cmd->GetLabelFn ? ref.Cmd->GetLabelFn() : ref.Cmd->Label;
        if (!label.IsEmpty() && !label.StartsWith("##"))
            return TimeGUI::CalcTextSize(label).x + 20.0f;
    }
    return 32.0f;
}

static float CalcGroupWidth(const TEArray<PlacedCommandRef> &items, float gap)
{
    float w = 0.0f;
    for (size_t i = 0; i < items.Num(); ++i)
    {
        if (i > 0)
            w += gap;
        w += EstimatePlacedWidth(items[i]);
    }
    return w;
}

static void RenderToolbarItem(const PlacedCommandRef &ref)
{
    auto *cmd = ref.Cmd;
    if (!cmd)
        return;
    if (ref.Place && ref.Place->CustomDrawFn)
    {
        ref.Place->CustomDrawFn();
        return;
    }

    const bool enabled = !cmd->IsEnabledFn || cmd->IsEnabledFn();
    const TEString label = cmd->GetLabelFn ? cmd->GetLabelFn() : cmd->Label;
    TEString tooltip = cmd->GetTooltipFn ? cmd->GetTooltipFn() : cmd->Tooltip;
    if (cmd->HasShortcut)
    {
        const TEString chord = EditorShortcutSystem::FormatChord(cmd->Shortcut);
        if (!chord.IsEmpty())
            tooltip = tooltip.IsEmpty() ? chord : (tooltip + " (" + chord + ")");
    }

    ButtonConfig bcfg;
    bcfg.Primary = cmd->IsActiveFn && cmd->IsActiveFn();
    bcfg.Disabled = !enabled;
    bcfg.Tooltip = tooltip;
    if (ref.Place && ref.Place->Width > 0.0f)
        bcfg.Width = UIDimension::Px(ref.Place->Width);
    bcfg.Height = UIDimension::Px(26.0f);

    const TEString btnText = label.IsEmpty() ? cmd->ID : label;
    if (TimeGUI::Button(btnText + "##tb_" + cmd->ID, bcfg) && enabled && cmd->ExecuteFn)
        cmd->ExecuteFn();
}

static void RenderToolbarGroup(EEditorSlot slot)
{
    static TEArray<PlacedCommandRef> s_GroupItems;
    CollectSlotCommandsInto(slot, s_GroupItems);
    for (size_t i = 0; i < s_GroupItems.Num(); ++i)
        RenderToolbarItem(s_GroupItems[i]);
}

void EditorBarSystem::RenderToolbar()
{
    TE_PROFILE_CATEGORY("UI", "EditorBar::Toolbar");
    const float toolbarHeight = 38.0f;
    const float gap = 8.0f;
    const float totalW = TimeGUI::GetDisplaySize().x;
    const UITheme theme = TimeGUI::GetTheme();

    TimeGUI::BeginChromeRegion("##EditorToolbarChrome", UIRect{0.0f, 26.0f, totalW, toolbarHeight});

    // Crisp full-width toolbar chrome directly below MenuBar (y = 26..64)
    TimeGUI::GetDrawList().AddRectFilled(TEVector2(0.0f, 26.0f), TEVector2(totalW, 26.0f + toolbarHeight),
                                         theme.PanelHeader);
    TimeGUI::GetDrawList().AddLine(TEVector2(0.0f, 26.0f + toolbarHeight), TEVector2(totalW, 26.0f + toolbarHeight),
                                   theme.Border, 1.0f);

    static TEArray<PlacedCommandRef> s_LeftItems;
    static TEArray<PlacedCommandRef> s_CenterItems;
    static TEArray<PlacedCommandRef> s_RightItems;
    CollectSlotCommandsInto(EEditorSlot::ToolbarLeft, s_LeftItems);
    CollectSlotCommandsInto(EEditorSlot::ToolbarCenter, s_CenterItems);
    CollectSlotCommandsInto(EEditorSlot::ToolbarRight, s_RightItems);
    const TEArray<PlacedCommandRef> &leftItems = s_LeftItems;
    const TEArray<PlacedCommandRef> &centerItems = s_CenterItems;
    const TEArray<PlacedCommandRef> &rightItems = s_RightItems;

    const float centerW = CalcGroupWidth(centerItems, gap);
    const float rightW = CalcGroupWidth(rightItems, gap);
    const float barY = 26.0f + (toolbarHeight - 30.0f) * 0.5f;

    // Left Region (independent overlay so regions never collide)
    float leftEndX = 8.0f;
    if (!leftItems.IsEmpty())
    {
        TimeGUI::BeginOverlay(TEVector2(8.0f, barY), Max(260.0f, totalW * 0.38f), gap, false);
        TimeGUI::BeginRow(gap, 30.0f, UIAlign::Center);
        for (size_t i = 0; i < leftItems.Num(); ++i)
            RenderToolbarItem(leftItems[i]);
        const UIRect lastLeft = TimeGUI::GetItemRect();
        leftEndX = lastLeft.X + lastLeft.W + gap;
        TimeGUI::EndRow();
        TimeGUI::EndOverlay();
    }

    // Center Region (dynamically centered across toolbar width)
    float centerEndX = leftEndX;
    if (!centerItems.IsEmpty())
    {
        float centerX = (totalW - centerW) * 0.5f;
        if (centerX < leftEndX + gap)
            centerX = leftEndX + gap;
        const float maxCenterW = Max(centerW + 32.0f, totalW - centerX - rightW - 24.0f);
        TimeGUI::BeginOverlay(TEVector2(centerX, barY), maxCenterW, gap, false);
        TimeGUI::BeginRow(gap, 30.0f, UIAlign::Center);
        for (size_t i = 0; i < centerItems.Num(); ++i)
            RenderToolbarItem(centerItems[i]);
        const UIRect lastCenter = TimeGUI::GetItemRect();
        centerEndX = lastCenter.X + lastCenter.W + gap;
        TimeGUI::EndRow();
        TimeGUI::EndOverlay();
    }

    // Right Region (pinned cleanly to right edge)
    if (!rightItems.IsEmpty())
    {
        float rightX = totalW - rightW - 12.0f;
        if (rightX < centerEndX + gap)
            rightX = centerEndX + gap;
        TimeGUI::BeginOverlay(TEVector2(rightX, barY), rightW + 24.0f, gap, false);
        TimeGUI::BeginRow(gap, 30.0f, UIAlign::Center);
        for (size_t i = 0; i < rightItems.Num(); ++i)
            RenderToolbarItem(rightItems[i]);
        TimeGUI::EndRow();
        TimeGUI::EndOverlay();
    }

    TimeGUI::EndChromeRegion();
}

void EditorBarSystem::RenderViewportOverlays(const TEVector2 &vpMin, const TEVector2 &vpSize)
{
    const float pad = 10.0f;
    const EEditorSlot slots[4] = {EEditorSlot::ViewportTL, EEditorSlot::ViewportTR, EEditorSlot::ViewportBL,
                                  EEditorSlot::ViewportBR};
    const TEVector2 origins[4] = {
        TEVector2(vpMin.x + pad, vpMin.y + pad),
        TEVector2(vpMin.x + vpSize.x - 240.0f - pad, vpMin.y + pad),
        TEVector2(vpMin.x + pad, vpMin.y + vpSize.y - 36.0f - pad),
        TEVector2(vpMin.x + vpSize.x - 240.0f - pad, vpMin.y + vpSize.y - 36.0f - pad),
    };

    static TEArray<PlacedCommandRef> s_OverlayItems;
    for (int sIdx = 0; sIdx < 4; ++sIdx)
    {
        CollectSlotCommandsInto(slots[sIdx], s_OverlayItems);
        if (s_OverlayItems.IsEmpty())
            continue;
        TimeGUI::BeginOverlay(origins[sIdx], 240.0f, 4.0f, true);
        for (size_t i = 0; i < s_OverlayItems.Num(); ++i)
            RenderToolbarItem(s_OverlayItems[i]);
        TimeGUI::EndOverlay();
    }
}

// =============================================================================
// EditorPanelSystem (Mode-Filtered Native ForgeUI Panels + Floating Z-Order)
// =============================================================================
static uint64_t s_FloatingFocusCounter = 1u;

static void RenderSinglePanel(EditorPanelComponent &panel, TERef<EditorLayer> editor, bool isFloating)
{
    const bool hasTheme = panel.CustomTheme.has_value();
    if (hasTheme)
        TimeGUI::PushTheme(panel.CustomTheme.value());

    if (panel.ManagesOwnWindow)
    {
        const char *scopeName = Instrumentor::Get().InternScopeName(panel.PanelId);
        TE_PROFILE_CATEGORY("UI", scopeName);

        if (panel.DrawWithEditorFn)
            panel.DrawWithEditorFn(editor);
        else if (panel.DrawFn)
            panel.DrawFn();

        if (panel.IsOpenFn)
            panel.Open = panel.IsOpenFn();
        if (isFloating && TimeGUI::IsMouseClicked(0) &&
            (TimeGUI::IsWindowHovered(panel.Title) || TimeGUI::IsWindowHovered(panel.PanelId)))
        {
            panel.LastFocusFrame = ++s_FloatingFocusCounter;
        }
    }
    else
    {
        WindowConfig wcfg;
        wcfg.Open = &panel.Open;
        const TEString winTitle = panel.Title.IsEmpty() ? panel.PanelId : panel.Title;
        if (ScopedWindow win{winTitle, wcfg})
        {
            if (isFloating && TimeGUI::IsMouseClicked(0) && TimeGUI::IsWindowHovered())
                panel.LastFocusFrame = ++s_FloatingFocusCounter;
            if (panel.Retained && panel.SignalId != 0)
            {
                const UISignalID sig = panel.SignalId;
                if (ScopedRetainedPanel rp{panel.PanelId, UIDimension::Grow(), UIDimension::Grow(), &sig, 1})
                {
                    if (panel.DrawWithEditorFn)
                        panel.DrawWithEditorFn(editor);
                    else if (panel.DrawFn)
                        panel.DrawFn();
                }
            }
            else if (panel.DrawWithEditorFn)
            {
                panel.DrawWithEditorFn(editor);
            }
            else if (panel.DrawFn)
            {
                panel.DrawFn();
            }
        }
        if (panel.SetOpenFn)
            panel.SetOpenFn(panel.Open);
    }

    if (hasTheme)
        TimeGUI::PopTheme();
}

void EditorPanelSystem::RenderPanels(TERef<EditorLayer> editor)
{
    TE_PROFILE_CATEGORY("UI", "EditorPanelSystem::RenderPanels");
    EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
    auto &panels = EditorWorld::GetPanels();
    static TEArray<EditorPanelComponent *> s_DockedScratch;
    static TEArray<EditorPanelComponent *> s_FloatingScratch;
    s_DockedScratch.Clear();
    s_FloatingScratch.Clear();

    for (size_t i = 0; i < panels.Num(); ++i)
    {
        auto &panel = panels[i];
        const bool isOpen = panel.IsOpenFn ? panel.IsOpenFn() : panel.Open;
        panel.Open = isOpen;
        if (!isOpen || (!panel.DrawFn && !panel.DrawWithEditorFn))
            continue;
        if (activeMode && activeMode->PanelPolicyFn && !activeMode->PanelPolicyFn(panel.PanelId))
            continue;

        const bool isDocked = (TimeGUI::GetWindowDockNode(panel.Title) != 0u) ||
                              (TimeGUI::GetWindowDockNode(panel.PanelId) != 0u);
        if (isDocked)
            s_DockedScratch.Add(&panel);
        else
            s_FloatingScratch.Add(&panel);
    }

    for (size_t i = 0; i < s_DockedScratch.Num(); ++i)
        RenderSinglePanel(*s_DockedScratch[i], editor, false);

    // Click-to-front Z-order: most recently focused floating panel renders last (on top)
    if (s_FloatingScratch.Num() > 1u)
    {
        s_FloatingScratch.StableSortBy([](EditorPanelComponent *a, EditorPanelComponent *b)
                                       { return a->LastFocusFrame < b->LastFocusFrame; });
    }
    for (size_t i = 0; i < s_FloatingScratch.Num(); ++i)
        RenderSinglePanel(*s_FloatingScratch[i], editor, true);
}

void EditorPanelSystem::RenderOverlays()
{
    auto &overlays = EditorWorld::GetOverlays();
    for (size_t i = 0; i < overlays.Num(); ++i)
    {
        if (overlays[i].Active && overlays[i].DrawFn)
            overlays[i].DrawFn();
    }
}

void EditorModalSystem::RenderModals()
{
    const auto &modals = EditorWorld::GetModals();
    bool anyOpen = false;
    for (size_t i = 0; i < modals.Num(); ++i)
    {
        if (modals[i].DrawFn && (!modals[i].IsOpenFn || modals[i].IsOpenFn()))
        {
            anyOpen = true;
            break;
        }
    }
    if (!anyOpen)
        return;

    TEArray<EditorModalComponent> snapshot = modals;
    for (size_t i = 0; i < snapshot.Num(); ++i)
    {
        const auto &modal = snapshot[i];
        if (!modal.DrawFn)
            continue;
        if (modal.IsOpenFn && !modal.IsOpenFn())
            continue;
        modal.DrawFn();
    }
}

// =============================================================================
// AssetEditorSystem (POD AssetEditorDescriptorComponent + Per-Asset Theme)
// =============================================================================
static uint32_t ComputeShortPathHash(const TEString &path)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < path.Length(); ++i)
    {
        char ch = path[i];
        if (ch == '\\')
            ch = '/';
        if (ch >= 'A' && ch <= 'Z')
            ch = static_cast<char>(ch - 'A' + 'a');
        h ^= static_cast<uint8_t>(ch);
        h *= 16777619u;
    }
    return h;
}

static TEString FormatHash4(uint32_t hash)
{
    static const char kHex[] = "0123456789abcdef";
    TEString out;
    out.Append(kHex[(hash >> 12) & 0xFu]);
    out.Append(kHex[(hash >> 8) & 0xFu]);
    out.Append(kHex[(hash >> 4) & 0xFu]);
    out.Append(kHex[hash & 0xFu]);
    return out;
}

TEString AssetEditorSystem::BuildSafeDockTitle(const TEString &assetPath,
                                               const TEArray<AssetEditorTabComponent> &existingTabs)
{
    constexpr size_t kMaxDockLen = 44u; // Strictly < ForgeUI's DockWindowEntry::name[48]

    TEString base = assetPath.GetFilename();
    if (base.EndsWith(".teasset", ESearchCase::IgnoreCase) && base.Length() > 8u)
        base = base.Substr(0, base.Length() - 8u);
    if (base.IsEmpty())
        base = "Asset";

    const TEString hash4 = FormatHash4(ComputeShortPathHash(assetPath));
    const TEString suffix = " [" + hash4 + "]";

    auto clampWithHash = [&](const TEString &label) -> TEString
    {
        if (label.Length() <= kMaxDockLen)
            return label;
        const size_t keep = (kMaxDockLen > suffix.Length() + 2u) ? (kMaxDockLen - suffix.Length() - 2u) : 8u;
        return label.Substr(0, keep) + ".." + suffix;
    };

    auto collides = [&](const TEString &candidate) -> bool
    {
        for (size_t i = 0; i < existingTabs.Num(); ++i)
        {
            if (existingTabs[i].AssetPath == assetPath)
                continue;
            const TEString &other =
                existingTabs[i].DockTitle.IsEmpty() ? existingTabs[i].Title : existingTabs[i].DockTitle;
            if (other.Equals(candidate, ESearchCase::IgnoreCase))
                return true;
        }
        return false;
    };

    TEString candidate = clampWithHash(base);
    if (!collides(candidate))
        return candidate;

    // Disambiguate duplicate filenames using immediate parent directory name if it fits
    const TEString parentDir = assetPath.GetParentPath().GetFilename();
    if (!parentDir.IsEmpty())
    {
        const TEString withParent = clampWithHash(parentDir + "/" + base);
        if (!collides(withParent))
            return withParent;
    }

    // Final deterministic hash suffix guaranteed <= 44 chars
    const size_t maxBase = (kMaxDockLen > suffix.Length()) ? (kMaxDockLen - suffix.Length()) : 8u;
    TEString hashed = (base.Length() > maxBase ? base.Substr(0, maxBase) : base) + suffix;
    if (!collides(hashed))
        return hashed;

    return FormatHash4(ComputeShortPathHash(assetPath)) + "_" + FormatHash4(ComputeShortPathHash(assetPath + "_2"));
}

static TEMutex s_OpenAssetTabsMutex;
static TEArray<TEString> s_PendingCloseAssetPaths;

AssetEditorTabComponent *AssetEditorSystem::OpenAsset(const TEString &assetPath, const TEString &assetType,
                                                      AssetHandle handle)
{
    TELockGuard<TEMutex> lock(s_OpenAssetTabsMutex);
    // Cancel any deferred close queued earlier for this same asset (e.g. reopen or capture sub-tab switch).
    for (size_t i = s_PendingCloseAssetPaths.Num(); i > 0; --i)
    {
        if (s_PendingCloseAssetPaths[i - 1u] == assetPath)
            s_PendingCloseAssetPaths.RemoveAt(i - 1u);
    }
    auto &tabs = EditorWorld::GetOpenAssetTabs();
    for (size_t i = 0; i < tabs.Num(); ++i)
    {
        if (tabs[i].AssetPath == assetPath)
        {
            tabs[i].Open = true;
            if (tabs[i].DockTitle.IsEmpty())
                tabs[i].DockTitle = BuildSafeDockTitle(assetPath, tabs);
            const uint32_t liveNode = TimeGUI::GetWindowDockNode(tabs[i].DockTitle);
            if (liveNode != 0u)
                TimeGUI::DockBuilderDockWindow(tabs[i].DockTitle, liveNode);
            else
                tabs[i].LastFocusFrame = ++s_FloatingFocusCounter;
            return &tabs[i];
        }
    }

    EditorWorld::EnsureTier0AssetEditors();

    AssetEditorTabComponent tab;
    tab.Title = assetPath.GetFilename();
    tab.DockTitle = BuildSafeDockTitle(assetPath, tabs);
    tab.AssetPath = assetPath;
    tab.AssetType = assetType;
    tab.LoadedAssetHandle = handle;

    uint32_t targetDockNode = EditorWorld::GetDockState().MainDockNodeId;
    if (targetDockNode == 0u)
        targetDockNode = EditorWorld::GetDockState().SlotNodeIds[static_cast<size_t>(EEditorDockSlot::Center)];
    if (targetDockNode == 0u)
        targetDockNode = TimeGUI::GetWindowDockNode("Viewport");
    if (targetDockNode == 0u)
        targetDockNode = TimeGUI::GetActiveDockSpaceId();
    tab.DockNodeId = targetDockNode;
    tab.Open = true;
    tabs.Add(tab);

    if (tab.DockNodeId != 0u)
        TimeGUI::DockBuilderDockWindow(tab.DockTitle, tab.DockNodeId);
    return &tabs.Back();
}

void AssetEditorSystem::QueueCloseAsset(const TEString &assetPath)
{
    if (assetPath.IsEmpty())
        return;
    {
        TELockGuard<TEMutex> lock(s_OpenAssetTabsMutex);
        for (size_t i = 0; i < s_PendingCloseAssetPaths.Num(); ++i)
        {
            if (s_PendingCloseAssetPaths[i] == assetPath)
                return;
        }
        s_PendingCloseAssetPaths.Add(assetPath);
    }
    TimeGUI::RequestRedraw();
}

void AssetEditorSystem::FlushPendingCloses()
{
    TEArray<TEString> toClose;
    {
        TELockGuard<TEMutex> lock(s_OpenAssetTabsMutex);
        if (s_PendingCloseAssetPaths.IsEmpty())
            return;
        toClose = TEMove(s_PendingCloseAssetPaths);
        s_PendingCloseAssetPaths.Clear();
    }
    for (size_t i = 0; i < toClose.Num(); ++i)
        CloseAsset(toClose[i]);
}

void AssetEditorSystem::CloseAsset(const TEString &assetPath)
{
    TEString assetType;
    TEString dockTitle;
    {
        TELockGuard<TEMutex> lock(s_OpenAssetTabsMutex);
        auto &tabs = EditorWorld::GetOpenAssetTabs();
        for (size_t i = 0; i < tabs.Num(); ++i)
        {
            if (tabs[i].AssetPath == assetPath)
            {
                assetType = tabs[i].AssetType;
                dockTitle = tabs[i].DockTitle;
                tabs.RemoveAt(i);
                break;
            }
        }
    }

    if (!dockTitle.IsEmpty())
        TimeGUI::UndockWindow(dockTitle);
    else
        TimeGUI::UndockWindow(assetPath.GetFilename());

    AssetEditorDescriptorComponent *desc =
        !assetType.IsEmpty() ? EditorWorld::FindAssetEditor(assetType) : EditorWorld::FindAssetEditorForPath(assetPath);
    if (desc && desc->OnCloseTabFn)
        desc->OnCloseTabFn(assetPath);

    EditorSavableComponent *sav = EditorWorld::FindSavable(assetPath);
    if (!sav || !sav->IsDirty())
        EditorWorld::UnregisterSavable(assetPath);
    TimeGUI::RequestRedraw();
}

bool AssetEditorSystem::SaveTab(AssetEditorTabComponent &tab)
{
    auto *desc = EditorWorld::FindAssetEditor(tab.AssetType);
    if (!desc)
        desc = EditorWorld::FindAssetEditorForPath(tab.AssetPath);
    if (desc && desc->SaveFn)
    {
        const bool ok = desc->SaveFn(tab);
        if (ok)
            tab.Dirty = false;
        return ok;
    }
    if (tab.LoadedAssetHandle != NullAssetHandle && !tab.AssetPath.IsEmpty())
    {
        const bool ok = AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath);
        if (ok)
            tab.Dirty = false;
        return ok;
    }
    return false;
}

void AssetEditorSystem::OnRender()
{
    TEArray<AssetEditorTabComponent> tabsSnapshot;
    {
        TELockGuard<TEMutex> lock(s_OpenAssetTabsMutex);
        tabsSnapshot = EditorWorld::GetOpenAssetTabs();
    }
    for (size_t i = 0; i < tabsSnapshot.Num(); ++i)
    {
        AssetEditorTabComponent &tab = tabsSnapshot[i];
        AssetEditorDescriptorComponent *desc = EditorWorld::FindAssetEditor(tab.AssetType);
        if (!desc)
            desc = EditorWorld::FindAssetEditorForPath(tab.AssetPath);
        if (desc && desc->OnRenderFn)
            desc->OnRenderFn(tab);
    }
}

void AssetEditorSystem::RenderOpenTabs()
{
    // Flush deferred closes BEFORE emitting any preview textures/SRVs into this frame's UI draw list.
    FlushPendingCloses();

    auto &tabs = EditorWorld::GetOpenAssetTabs();
    TEArray<TEString> pathsToClose;

    TEArray<AssetEditorTabComponent *> docked;
    TEArray<AssetEditorTabComponent *> floating;
    for (size_t i = 0; i < tabs.Num(); ++i)
    {
        if (!tabs[i].Open)
        {
            pathsToClose.Add(tabs[i].AssetPath);
            continue;
        }
        if (tabs[i].DockTitle.IsEmpty())
            tabs[i].DockTitle = BuildSafeDockTitle(tabs[i].AssetPath, tabs);
        const uint32_t liveDockNode = TimeGUI::GetWindowDockNode(tabs[i].DockTitle);
        tabs[i].DockNodeId = liveDockNode;
        if (liveDockNode != 0u)
            docked.Add(&tabs[i]);
        else
            floating.Add(&tabs[i]);
    }

    floating.StableSortBy([](AssetEditorTabComponent *a, AssetEditorTabComponent *b)
                          { return a->LastFocusFrame < b->LastFocusFrame; });

    const TEVector2 displaySize = TimeGUI::GetDisplaySize();
    const float floatW = Min(1080.0f, Max(480.0f, displaySize.x - 80.0f));
    const float floatH = Min(700.0f, Max(320.0f, displaySize.y - 120.0f));
    const TEVector2 floatPos(Max(20.0f, (displaySize.x - floatW) * 0.5f),
                             Max(74.0f, (displaySize.y - floatH) * 0.5f));

    auto renderTab = [&](AssetEditorTabComponent &tab, bool isFloating)
    {
        bool isOpen = tab.Open;
        EditorSavableComponent *sav = EditorWorld::FindSavable(tab.AssetPath);
        const bool isDirty = (sav && sav->IsDirty()) || tab.Dirty;
        tab.Dirty = isDirty;

        AssetEditorDescriptorComponent *desc = EditorWorld::FindAssetEditor(tab.AssetType);
        if (!desc)
            desc = EditorWorld::FindAssetEditorForPath(tab.AssetPath);

        UITheme customTheme;
        bool hasCustomTheme = false;
        if (desc && desc->CustomThemeFn)
        {
            TEOption<UITheme> maybeTheme = desc->CustomThemeFn();
            if (maybeTheme.has_value())
            {
                customTheme = maybeTheme.value();
                hasCustomTheme = true;
            }
        }
        ScopedTheme themeScope(customTheme, hasCustomTheme);

        const TEString &winTitle = tab.DockTitle;
        WindowConfig wcfg;
        wcfg.Open = &isOpen;
        if (isFloating)
        {
            wcfg.Pos = floatPos;
            wcfg.Size = TEVector2(floatW, floatH);
        }
        if (ScopedWindow win{winTitle, wcfg})
        {
            tab.DockNodeId = TimeGUI::GetWindowDockNode(winTitle);
            if (isFloating && TimeGUI::IsMouseClicked(0) && TimeGUI::IsWindowHovered())
                tab.LastFocusFrame = ++s_FloatingFocusCounter;

            if (TimeGUI::IsWindowFocused() && EditorWorld::FindSavable(tab.AssetPath))
                EditorWorld::SetActiveSavableId(tab.AssetPath);

            if (isDirty)
            {
                const UITheme curTheme = TimeGUI::GetTheme();
                auto dl = TimeGUI::GetDrawList();
                const UIRect winRect = TimeGUI::GetItemRect();
                const float dotRadius = 4.0f;
                const TEVector2 dotCenter(winRect.X + 14.0f, winRect.Y + 14.0f);
                dl.AddCircleFilled(dotCenter, dotRadius + 1.0f, TEColor(0.0f, 0.0f, 0.0f, 0.78f));
                dl.AddCircleFilled(dotCenter, dotRadius, curTheme.Warning);
            }

            if (!tab.AssetPath.IsEmpty() && EditorWorld::CanRevealAssetInPanel())
            {
                TimeGUI::BeginRow(6.0f, 22.0f, UIAlign::Center);
                if (EditorUtils::ButtonWithIcon("Browse##BrowseAsset", "UI/SearchIcon", TEVector4(),
                                                TEVector2(0.0f, 22.0f)))
                {
                    EditorWorld::RevealAssetInPanel(tab.AssetPath);
                }
                if (TimeGUI::IsItemHovered())
                    TimeGUI::SetTooltip("Browse to Asset in Content Browser");

                TEString displayPath =
                    EditorUtils::MakeProjectRelative(tab.AssetPath, Project::GetProjectDirectory());
                if (displayPath.Contains(":/") || displayPath.Contains(":\\") || displayPath.StartsWith("/"))
                    displayPath = tab.AssetPath.GetFilename();
                TimeGUI::TextMuted(displayPath);
                if (TimeGUI::IsItemHovered())
                    TimeGUI::SetTooltip(tab.AssetPath);
                TimeGUI::EndRow();
                TimeGUI::Separator();
            }

            const TEVector2 avail = TimeGUI::GetAvailableRegion();
            const float32 statusStripH = 28.0f;
            const float32 bodyH = Max(120.0f, avail.y - statusStripH - 6.0f);
            PanelConfig bodyCfg;
            bodyCfg.Width = UIDimension::Grow();
            bodyCfg.Height = UIDimension::Px(bodyH);
            bodyCfg.Border = false;
            bodyCfg.Scrollable = (!desc || (desc->Traits & EAssetEditorTrait_TScriptDualView) == 0);
            TimeGUI::BeginPanel("##AssetEditorBody", bodyCfg);
            if (desc && desc->DrawEditorFn)
            {
                desc->DrawEditorFn(tab);
            }
            else
            {
                TimeGUI::TextMuted(TEString::Format("No dedicated Asset Editor registered for extension: %s",
                                                    tab.AssetPath.GetExtension().c_str()));
            }
            TimeGUI::EndPanel();

            AssetEditorStatusInfo status;
            if (desc && desc->GetStatusInfoFn)
                status = desc->GetStatusInfoFn(tab);
            if (status.FileSizeBytes == 0 && !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
                status.FileSizeBytes = TEFileSystem::FileSize(tab.AssetPath);

            TimeGUI::BeginPanel("##AssetEditorStatusStrip", TEVector2(0.0f, statusStripH), true);
            TimeGUI::BeginRow(8.0f, 0.0f, UIAlign::Center, UIRowFlags::Shrink);
            if (status.ErrorCount > 0)
            {
                TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f),
                                     TEString::Format("%u Error%s", status.ErrorCount,
                                                      status.ErrorCount == 1 ? "" : "s"));
                if (status.WarningCount > 0)
                {
                    TimeGUI::TextColored(TEColor(1.0f, 0.82f, 0.25f, 1.0f),
                                         TEString::Format("%u Warn", status.WarningCount));
                }
            }
            else if (status.WarningCount > 0)
            {
                TimeGUI::TextColored(TEColor(1.0f, 0.82f, 0.25f, 1.0f),
                                     TEString::Format("%u Warning%s", status.WarningCount,
                                                      status.WarningCount == 1 ? "" : "s"));
            }
            else
            {
                TimeGUI::TextColored(TEColor(0.28f, 0.88f, 0.48f, 1.0f), "OK");
            }

            if (status.ValidateMs > 0.0f)
                TimeGUI::TextMuted(TEString::Format("%.2f ms", status.ValidateMs));

            const uint64 memBytes = PlatformUtils::GetProcessMemoryBytes();
            if (memBytes > 0)
            {
                TimeGUI::TextMuted("|");
                TimeGUI::TextMuted("App RAM: " + EditorUtils::FormatFileSize(memBytes));
            }

            TimeGUI::TextMuted("|");
            if (isDirty)
                TimeGUI::TextColored(TEColor(1.0f, 0.78f, 0.25f, 1.0f), "Unsaved");
            else if (!status.LastSavedTime.IsEmpty())
                TimeGUI::TextColored(TEColor(0.35f, 0.85f, 0.55f, 1.0f), "Saved " + status.LastSavedTime);
            else
                TimeGUI::TextMuted("Clean");

            if (status.FileSizeBytes > 0)
                TimeGUI::TextMuted("(" + EditorUtils::FormatFileSize(status.FileSizeBytes) + ")");

            for (size_t m = 0; m < status.Metrics.Num(); ++m)
            {
                if (status.Metrics[m].Key.IsEmpty() || status.Metrics[m].Value.IsEmpty())
                    continue;
                TimeGUI::TextMuted("|");
                TimeGUI::TextMuted(status.Metrics[m].Key + ":");
                TimeGUI::Text(status.Metrics[m].Value);
            }
            TimeGUI::EndRow();
            TimeGUI::EndPanel();
        }

        tab.Open = isOpen;
        if (!isOpen)
            pathsToClose.Add(tab.AssetPath);
    };

    for (size_t i = 0; i < docked.Num(); ++i)
        renderTab(*docked[i], false);
    for (size_t i = 0; i < floating.Num(); ++i)
        renderTab(*floating[i], true);

    for (size_t i = 0; i < pathsToClose.Num(); ++i)
        QueueCloseAsset(pathsToClose[i]);
}

TEArray<TEString> AssetEditorSystem::CollectSupportedImportExtensions()
{
    TEArray<TEString> out;
    auto &descs = EditorWorld::GetAssetEditors();
    for (size_t i = 0; i < descs.Num(); ++i)
    {
        for (size_t j = 0; j < descs[i].ImportExtensions.Num(); ++j)
            out.Add(descs[i].ImportExtensions[j]);
    }
    return out;
}

// =============================================================================
// EditorSettingsSystem (Unified Editor | Project Reflection-Driven Settings)
// =============================================================================
// =============================================================================
// EditorDragDropSystem (Replaces legacy DragDropManager)
// =============================================================================
TEArray<TEString> DragDropPayload::AsPathArray() const
{
    if (!Data || DataSize == 0)
        return {};
    if (PayloadType == TE_DND_CONTENT_BROWSER_ITEMS || PayloadType == TE_DND_OS_FILES)
        return EditorDragDropSystem::DecodeStringArray(Data, DataSize);
    if (PayloadType == TE_DND_ASSET_PATH)
    {
        TEArray<TEString> arr;
        arr.Add(AsString());
        return arr;
    }
    return {};
}

uint64_t DragDropPayload::AsEntityID() const
{
    if (!Data || DataSize == 0)
        return 0;
    if (DataSize == sizeof(uint64_t))
    {
        uint64_t id = 0;
        memcpy(&id, Data, sizeof(uint64_t));
        return id;
    }
    return static_cast<uint64_t>(strtoull(AsString().c_str(), nullptr, 10));
}

TEArray<uint64_t> DragDropPayload::AsEntityIDArray() const
{
    if (!Data || DataSize == 0)
        return {};
    if (PayloadType == TE_DND_ENTITY_LIST)
        return EditorDragDropSystem::DecodeEntityArray(Data, DataSize);
    if (PayloadType == TE_DND_ENTITY_ID)
    {
        TEArray<uint64_t> arr;
        arr.Add(AsEntityID());
        return arr;
    }
    return {};
}

bool EditorDragDropSystem::BeginSource(const TEString &type, const void *data, size_t size, const TEString &tooltip)
{
    if (ScopedDragSource src{})
    {
        TimeGUI::SetDragDropPayload(type, data, size);
        if (!tooltip.empty())
            TimeGUIToolkit::DrawDragGhost(tooltip, type);
        return true;
    }
    return false;
}

bool EditorDragDropSystem::BeginSourceString(const TEString &type, const TEString &str, const TEString &tooltip)
{
    return BeginSource(type, str.c_str(), str.Length() + 1, tooltip.empty() ? str : tooltip);
}

bool EditorDragDropSystem::BeginSourcePathArray(const TEArray<TEString> &paths, const TEString &tooltip)
{
    if (paths.IsEmpty())
        return false;
    if (paths.Size() == 1)
        return BeginSourceString(TE_DND_ASSET_PATH, paths[0], tooltip.empty() ? paths[0] : tooltip);
    auto encoded = EncodeStringArray(paths);
    TEString t = tooltip.empty() ? (TEString::FromInt(static_cast<int>(paths.Size())) + " items") : tooltip;
    return BeginSource(TE_DND_CONTENT_BROWSER_ITEMS, encoded.GetData(), encoded.Size(), t);
}

bool EditorDragDropSystem::BeginSourceEntity(uint64_t entityId, const TEString &entityName)
{
    TEString tooltip = entityName.empty() ? ("Entity " + TEString::FromInt(static_cast<int>(entityId))) : entityName;
    return BeginSource(TE_DND_ENTITY_ID, &entityId, sizeof(uint64_t), tooltip);
}

bool EditorDragDropSystem::BeginSourceEntityArray(const TEArray<uint64_t> &entityIds, const TEString &tooltip)
{
    if (entityIds.IsEmpty())
        return false;
    if (entityIds.Size() == 1)
        return BeginSourceEntity(entityIds[0], tooltip);
    auto encoded = EncodeEntityArray(entityIds);
    TEString t = tooltip.empty() ? (TEString::FromInt(static_cast<int>(entityIds.Size())) + " Entities") : tooltip;
    return BeginSource(TE_DND_ENTITY_LIST, encoded.GetData(), encoded.Size(), t);
}

bool EditorDragDropSystem::ExecuteTarget(const TEString &targetContextId, void *userData, TERef<EditorLayer> editor,
                                         const TEString &allowedPayloadType)
{
    if (ScopedDragTarget target{})
    {
        const TimeGUIDragDropPayload accepted = TimeGUI::AcceptDragDropPayload(allowedPayloadType);
        if (accepted.Active && accepted.Data)
        {
            const TEVector4 itemRect = TimeGUI::GetItemRect();
            DragDropContext context;
            context.TargetContextId = targetContextId;
            context.ScreenPosition = TimeGUI::GetMousePos();
            context.LocalTargetPosition = context.ScreenPosition - TEVector2(itemRect.x, itemRect.y);
            context.TargetUserData = userData;
            context.Editor = editor;
            if (editor)
                context.ActiveScene = editor->GetActiveScene();

            DragDropPayload payload;
            payload.PayloadType = accepted.Type;
            payload.Data = accepted.Data;
            payload.DataSize = accepted.DataSize;
            payload.IsPreview = false;
            payload.IsDelivery = true;

            const DragDropRule *rule = EditorWorld::FindDragDropRule(payload.PayloadType, targetContextId, &context,
                                                                     &payload, payload.Data, payload.DataSize);
            if (rule)
            {
                TE_CORE_INFO("EditorDragDropSystem: Delivered '{0}' ({1} B) to '{2}' (Rule: '{3}')",
                             payload.PayloadType, payload.DataSize, targetContextId, rule->RuleId);
                if (rule->OnDropCtxFn)
                    return rule->OnDropCtxFn(&context, &payload);
                if (rule->OnDropFn)
                {
                    rule->OnDropFn(payload.Data, payload.DataSize);
                    return true;
                }
            }
        }
    }
    return false;
}

void EditorDragDropSystem::DrawDropTargetHighlight(const TEVector2 &min, const TEVector2 &max, bool isValid,
                                                   float rounding)
{
    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const UITheme theme = TimeGUI::GetTheme();
    const TEColor base = isValid ? theme.Accent : theme.Error;
    dl.AddRectFilled(min, max, TEColor(base.r, base.g, base.b, 0.16f), rounding);
    dl.AddRect(min, max, base, rounding, 2.0f);
}

TEArray<uint8_t> EditorDragDropSystem::EncodeStringArray(const TEArray<TEString> &strings)
{
    TEArray<uint8_t> buffer;
    uint32_t count = static_cast<uint32_t>(strings.Size());
    size_t totalBytes = sizeof(uint32_t);
    for (size_t i = 0; i < strings.Size(); ++i)
        totalBytes += sizeof(uint32_t) + strings[i].Length();
    buffer.Resize(totalBytes);
    size_t offset = 0;
    memcpy(buffer.GetData() + offset, &count, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    for (size_t i = 0; i < strings.Size(); ++i)
    {
        const TEString &s = strings[i];
        uint32_t len = static_cast<uint32_t>(s.Length());
        memcpy(buffer.GetData() + offset, &len, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        if (len > 0)
        {
            memcpy(buffer.GetData() + offset, s.c_str(), len);
            offset += len;
        }
    }
    return buffer;
}

TEArray<TEString> EditorDragDropSystem::DecodeStringArray(const void *data, size_t size)
{
    if (!data || size < sizeof(uint32_t))
        return {};
    size_t offset = 0;
    uint32_t count = 0;
    memcpy(&count, static_cast<const uint8_t *>(data) + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    TEArray<TEString> result;
    result.Reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        if (offset + sizeof(uint32_t) > size)
            break;
        uint32_t len = 0;
        memcpy(&len, static_cast<const uint8_t *>(data) + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);
        if (offset + len > size)
            break;
        result.Add(TEString(reinterpret_cast<const char *>(static_cast<const uint8_t *>(data) + offset), len));
        offset += len;
    }
    return result;
}

TEArray<uint8_t> EditorDragDropSystem::EncodeEntityArray(const TEArray<uint64_t> &entities)
{
    TEArray<uint8_t> buffer;
    uint32_t count = static_cast<uint32_t>(entities.Size());
    buffer.Resize(sizeof(uint32_t) + count * sizeof(uint64_t));
    memcpy(buffer.GetData(), &count, sizeof(uint32_t));
    if (count > 0)
        memcpy(buffer.GetData() + sizeof(uint32_t), entities.GetData(), count * sizeof(uint64_t));
    return buffer;
}

TEArray<uint64_t> EditorDragDropSystem::DecodeEntityArray(const void *data, size_t size)
{
    if (!data || size < sizeof(uint32_t))
        return {};
    size_t offset = 0;
    uint32_t count = 0;
    memcpy(&count, static_cast<const uint8_t *>(data) + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    TEArray<uint64_t> result;
    result.Reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        if (offset + sizeof(uint64_t) > size)
            break;
        uint64_t id = 0;
        memcpy(&id, static_cast<const uint8_t *>(data) + offset, sizeof(uint64_t));
        offset += sizeof(uint64_t);
        result.Add(id);
    }
    return result;
}

bool EditorDragDropSystem::ValidateExtension(const TEString &path, const TEString &expectedExtensions)
{
    if (expectedExtensions.empty() || expectedExtensions == "*")
        return true;
    const TEString lowerPath = path.ToLower();
    TEArray<TEString> exts = expectedExtensions.ToLower().Split(',');
    for (size_t i = 0; i < exts.Size(); ++i)
    {
        const TEString ext = exts[i].Trim();
        if (ext.empty() || ext == "*" || lowerPath.EndsWith(ext))
            return true;
    }
    return false;
}

bool EditorDragDropSystem::IsDescendantOf(TERef<Scene> scene, uint64_t candidateChildId, uint64_t candidateParentId)
{
    if (!scene || candidateChildId == 0 || candidateParentId == 0)
        return false;
    if (candidateChildId == candidateParentId)
        return true;
    EntityManager &em = scene->GetEntityManager();
    EntityID currentID = candidateParentId;
    while (currentID != 0 && em.IsValid(currentID))
    {
        Entity current(currentID, &em);
        auto *tc = current.GetComponent<TransformComponent>();
        if (!tc || tc->Parent == 0)
            break;
        if (tc->Parent == candidateChildId)
            return true;
        currentID = tc->Parent;
    }
    return false;
}

static void SortSettingsPagesByCategory(TEArray<SettingsPageComponent *> &pages)
{
    TEMap<TEString, int32_t> categoryMinOrder;
    for (size_t i = 0; i < pages.Num(); ++i)
    {
        const TEString &cat = pages[i]->Category;
        int32_t *existing = categoryMinOrder.Find(cat);
        if (!existing || pages[i]->Order < *existing)
            categoryMinOrder[cat] = pages[i]->Order;
    }

    pages.StableSortBy([&categoryMinOrder](SettingsPageComponent *a, SettingsPageComponent *b)
                       {
                           if (a->Category != b->Category)
                           {
                               const int32_t *ordA = categoryMinOrder.Find(a->Category);
                               const int32_t *ordB = categoryMinOrder.Find(b->Category);
                               const int32_t minA = ordA ? *ordA : a->Order;
                               const int32_t minB = ordB ? *ordB : b->Order;
                               if (minA != minB)
                                   return minA < minB;
                               return a->Category < b->Category;
                           }
                           if (a->Order != b->Order)
                               return a->Order < b->Order;
                           return a->DisplayName < b->DisplayName;
                       });
}

void EditorSettingsSystem::RenderSettingsPanel(ESettingsScope scope, TEString &searchQuery, int32_t &selectedPageIdx)
{
    auto &allPages = EditorWorld::GetSettingsPages();
    TEArray<SettingsPageComponent *> pages;

    for (size_t i = 0; i < allPages.Num(); ++i)
    {
        if (allPages[i].Scope != scope)
            continue;
        if (!searchQuery.IsEmpty())
        {
            const bool matchMeta =
                allPages[i].DisplayName.Contains(searchQuery, ESearchCase::IgnoreCase) ||
                allPages[i].Category.Contains(searchQuery, ESearchCase::IgnoreCase) ||
                allPages[i].Tooltip.Contains(searchQuery, ESearchCase::IgnoreCase);
            bool matchReflectedField = false;
            if (!matchMeta && allPages[i].TargetStructTypeId != TE_INVALID_TYPE_ID)
            {
                const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(allPages[i].TargetStructTypeId);
                if (const TEStruct *st = TEReflectionRegistry::Get().FindStruct(typeName))
                {
                    for (size_t pi = 0; pi < st->Properties.Num(); ++pi)
                    {
                        const auto &p = st->Properties[pi];
                        if (p.GetName().Contains(searchQuery, ESearchCase::IgnoreCase) ||
                            p.GetDisplayName().Contains(searchQuery, ESearchCase::IgnoreCase) ||
                            p.GetCategory().Contains(searchQuery, ESearchCase::IgnoreCase))
                        {
                            matchReflectedField = true;
                            break;
                        }
                    }
                }
            }
            if (!matchMeta && !matchReflectedField)
                continue;
        }
        pages.Add(&allPages[i]);
    }

    SortSettingsPagesByCategory(pages);

    const TEString scopeKey = (scope == ESettingsScope::Editor) ? "EdSettings" : "ProjSettings";
    TimeGUIToolkit::SearchBox(scopeKey + "Search", searchQuery, "Filter settings & properties...");
    TimeGUI::Spacing(6.0f);

    if (pages.IsEmpty())
    {
        TimeGUI::TextMuted("No settings pages match the current filter.");
        return;
    }

    if (selectedPageIdx < 0 || selectedPageIdx >= static_cast<int32_t>(pages.Num()))
        selectedPageIdx = 0;

    if (ScopedRow splitRow{8.0f})
    {
        // Left Sidebar: Categorized Page Selector
        if (ScopedPanel sidebar{scopeKey + "Sidebar", TEVector2(214.0f, 0.0f), true})
        {
            TEString lastCategory;
            for (int32_t i = 0; i < static_cast<int32_t>(pages.Num()); ++i)
            {
                SettingsPageComponent *page = pages[static_cast<size_t>(i)];
                if (!page->Category.IsEmpty() && page->Category != lastCategory)
                {
                    if (!lastCategory.IsEmpty())
                        TimeGUI::Spacing(2.0f);
                    lastCategory = page->Category;
                    TimeGUI::TextMuted(lastCategory);
                    TimeGUI::Separator();
                }

                const TEString label = page->DisplayName.IsEmpty() ? page->PageId : page->DisplayName;
                ButtonConfig btnCfg;
                btnCfg.Primary = (selectedPageIdx == i);
                btnCfg.Width = UIDimension::Px(192.0f);
                btnCfg.Height = UIDimension::Px(24.0f);
                btnCfg.Tooltip = page->Tooltip;
                if (TimeGUI::Button(label + "##" + page->PageId, btnCfg))
                    selectedPageIdx = i;
            }
        }

        // Right Content Area: Active Settings Page
        if (ScopedPanel content{scopeKey + "Content", TEVector2(0.0f, 0.0f), true})
        {
            SettingsPageComponent *active = pages[static_cast<size_t>(selectedPageIdx)];
            if (active)
            {
                const UITheme theme = TimeGUI::GetTheme();
                if (!active->Category.IsEmpty())
                {
                    if (ScopedRow crumbRow{6.0f, 26.0f, UIAlign::Center})
                    {
                        ButtonConfig catCfg;
                        catCfg.Width = UIDimension::Fit();
                        catCfg.Height = UIDimension::Px(22.0f);
                        catCfg.Tooltip = "Jump to first page in " + active->Category;
                        if (TimeGUI::Button(active->Category + "##CrumbCat", catCfg))
                        {
                            for (int32_t ci = 0; ci < static_cast<int32_t>(pages.Num()); ++ci)
                            {
                                if (pages[static_cast<size_t>(ci)]->Category == active->Category)
                                {
                                    selectedPageIdx = ci;
                                    break;
                                }
                            }
                        }
                        TimeGUI::TextMuted("/");
                        TimeGUI::Label(active->DisplayName, 14.0f, theme.TextPrimary);
                    }
                    TimeGUI::Separator();
                }
                else
                {
                    TimeGUIToolkit::SectionHeader(active->DisplayName);
                }

                if (active->RequiresRestart)
                {
                    const UITheme theme = TimeGUI::GetTheme();
                    TimeGUI::TextColored(theme.Warning,
                                         "Notice: Changes on this page require an application restart to take effect.");
                    TimeGUI::Spacing(4.0f);
                    TimeGUI::Separator();
                    TimeGUI::Spacing(4.0f);
                }

                if (active->CustomDrawFn)
                {
                    active->CustomDrawFn();
                }
                else if (active->TargetStructTypeId != TE_INVALID_TYPE_ID && active->TargetDataPtr != nullptr)
                {
                    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(active->TargetStructTypeId);
                    bool edited = false;
                    if (!typeName.IsEmpty() && (TEReflectionRegistry::Get().FindStruct(typeName) != nullptr ||
                                                TEReflectionRegistry::Get().FindClass(typeName) != nullptr))
                    {
                        edited = TEPropertyDrawerRegistry::Get().DrawReflectedStruct(typeName, active->TargetDataPtr,
                                                                                     searchQuery);
                    }
                    else
                    {
                        edited = TEPropertyDrawerRegistry::Get().DrawByTypeId(
                            active->TargetStructTypeId, active->TargetDataPtr, active->DisplayName);
                    }
                    if (edited && active->OnChangedFn)
                        active->OnChangedFn();
                }

                if (active->ResetToDefaultsFn)
                {
                    TimeGUI::Spacing(8.0f);
                    TimeGUI::Separator();
                    TimeGUI::Spacing(4.0f);
                    if (TimeGUI::Button("Reset to Defaults##" + active->PageId, TEVector2(180.0f, 26.0f)))
                    {
                        active->ResetToDefaultsFn();
                        if (active->OnChangedFn)
                            active->OnChangedFn();
                    }
                }
            }
        }
    }
}

int32_t EditorSettingsSystem::FindSortedPageIndex(ESettingsScope scope, const TEString &pageIdOrName)
{
    auto &allPages = EditorWorld::GetSettingsPages();
    TEArray<SettingsPageComponent *> pages;
    for (size_t i = 0; i < allPages.Num(); ++i)
    {
        if (allPages[i].Scope == scope)
            pages.Add(&allPages[i]);
    }
    SortSettingsPagesByCategory(pages);
    for (int32_t i = 0; i < static_cast<int32_t>(pages.Num()); ++i)
    {
        if (pages[static_cast<size_t>(i)]->PageId.Equals(pageIdOrName, ESearchCase::IgnoreCase) ||
            pages[static_cast<size_t>(i)]->DisplayName.Equals(pageIdOrName, ESearchCase::IgnoreCase))
            return i;
    }
    return -1;
}

TEArray<TEString> EditorSettingsSystem::CollectScopePageIds(ESettingsScope scope)
{
    auto &allPages = EditorWorld::GetSettingsPages();
    TEArray<SettingsPageComponent *> pages;
    for (size_t i = 0; i < allPages.Num(); ++i)
    {
        if (allPages[i].Scope == scope)
            pages.Add(&allPages[i]);
    }
    SortSettingsPagesByCategory(pages);
    TEArray<TEString> ids;
    for (size_t i = 0; i < pages.Num(); ++i)
        ids.Add(pages[i]->PageId);
    return ids;
}

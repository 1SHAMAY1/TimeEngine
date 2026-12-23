#include "SpriteEditorLayer.hpp"
#include "Log.h"
#include "ShortcutManager.hpp"
#include "SpriteMode.hpp"
#include "Submodes/ISubmode.hpp"
#include "TimeGUI.hpp"

SpriteEditorLayer::SpriteEditorLayer(const TEString &name) : Layer(name) { m_SpriteMode = CreateScope<SpriteMode>(); }

SpriteEditorLayer::~SpriteEditorLayer() {}

void SpriteEditorLayer::OnAttach()
{
    TE_CORE_INFO("[SpriteEditorLayer] Attached.");
    if (m_SpriteMode)
    {
        m_SpriteMode->OnEnter();
    }

    // Register Sprite Studio shortcuts with ShortcutManager (remappable, no hardcoded key polling)
    auto Reg = [this](const char *id, const char *display, const char *category, const char *context, KeyCode key,
                      KeyModifier mods = KeyModifier::None)
    {
        Shortcut sc;
        sc.ID = id;
        sc.DisplayName = display;
        sc.Category = category;
        sc.Context = context;
        sc.Key = key;
        sc.Modifiers = mods;
        sc.IsContextActive = [this]() { return m_IsStudioFocused && !TimeGUI::GetIO().WantTextInput; };
        ShortcutManager::RegisterShortcut(sc);
    };

    // Gizmo shortcuts (shared IDs with EditorGizmoOverlays)
    Reg("Gizmo_Select", "Gizmo: Select", "Sprite Studio", "SpriteStudio", Key::Q);
    Reg("Gizmo_Translate", "Gizmo: Translate", "Sprite Studio", "SpriteStudio", Key::W);
    Reg("Gizmo_Rotate", "Gizmo: Rotate", "Sprite Studio", "SpriteStudio", Key::E);
    Reg("Gizmo_Scale", "Gizmo: Scale", "Sprite Studio", "SpriteStudio", Key::R);

    // Pixel Paint shortcuts
    Reg("Pixel_Marquee", "Rect Marquee Select", "Pixel Paint", "SpriteStudio", Key::M);
    Reg("Pixel_MagicWand", "Magic Wand Select", "Pixel Paint", "SpriteStudio", Key::G);
    Reg("Pixel_BrushDec", "Decrease Brush Size", "Pixel Paint", "SpriteStudio", Key::LeftBracket);
    Reg("Pixel_BrushInc", "Increase Brush Size", "Pixel Paint", "SpriteStudio", Key::RightBracket);

    // Vector Editor shortcuts
    Reg("Vector_NodeEdit", "Node / Vertex Edit", "Vector Editor", "SpriteStudio", Key::N);
    Reg("Vector_AddVertex", "Add Vertex on Edge", "Vector Editor", "SpriteStudio", Key::K);
    Reg("Vector_Arc", "Arc / Curve Tool", "Vector Editor", "SpriteStudio", Key::U);
    Reg("Vector_Polygon", "Polygon Tool", "Vector Editor", "SpriteStudio", Key::Y);

    // Common selection / clipboard / action shortcuts
    Reg("Sprite_SelectAll", "Select All Pixels", "Sprite Studio", "SpriteStudio", Key::A, KeyModifier::Ctrl);
    Reg("Sprite_Copy", "Copy Selection", "Sprite Studio", "SpriteStudio", Key::C, KeyModifier::Ctrl);
    Reg("Sprite_Cut", "Cut Selection", "Sprite Studio", "SpriteStudio", Key::X, KeyModifier::Ctrl);
    Reg("Sprite_Paste", "Paste Selection", "Sprite Studio", "SpriteStudio", Key::V, KeyModifier::Ctrl);
    Reg("Sprite_Commit", "Commit Path / Selection", "Sprite Studio", "SpriteStudio", Key::Enter);
    Reg("Sprite_Cancel", "Cancel Path / Selection", "Sprite Studio", "SpriteStudio", Key::Escape);
    Reg("Sprite_Delete", "Delete Selected", "Sprite Studio", "SpriteStudio", Key::Delete);

    ShortcutManager::AddListener("SpriteEditorLayer",
                                 [this](const TEString &shortcutId) { return OnShortcut(shortcutId); });
}

void SpriteEditorLayer::OnDetach()
{
    TE_CORE_INFO("[SpriteEditorLayer] Detached.");
    m_IsStudioFocused = false;
    ShortcutManager::RemoveListener("SpriteEditorLayer");

    const char *registeredIds[] = {"Gizmo_Select",     "Gizmo_Translate",  "Gizmo_Rotate",   "Gizmo_Scale",
                                   "Pixel_Marquee",    "Pixel_MagicWand",  "Pixel_BrushDec", "Pixel_BrushInc",
                                   "Vector_NodeEdit",  "Vector_AddVertex", "Vector_Arc",     "Vector_Polygon",
                                   "Sprite_SelectAll", "Sprite_Copy",      "Sprite_Cut",     "Sprite_Paste",
                                   "Sprite_Commit",    "Sprite_Cancel",    "Sprite_Delete"};
    for (const char *id : registeredIds)
        ShortcutManager::UnregisterShortcut(id);

    if (m_SpriteMode)
    {
        m_SpriteMode->OnExit();
    }
}

void SpriteEditorLayer::OnUpdate(Timestep ts)
{
    float dt = ts.GetSeconds();
    if (dt <= 0.0f || dt > 0.1f)
    {
        dt = TimeGUI::GetIO().DeltaTime;
        if (dt <= 0.0f || dt > 0.1f)
            dt = 0.016f;
    }

    if (m_SpriteMode)
    {
        m_SpriteMode->OnUpdate(dt);
    }
}

void SpriteEditorLayer::OnTimeGUIRender()
{
    if (!m_SpriteMode)
        return;

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(8, 8));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 6.0f);
    TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(8, 8));

    TimeGUI::Begin("Sprite Studio", nullptr, TimeGUIWindowFlags_NoCollapse | TimeGUIWindowFlags_NoMove);
    m_IsStudioFocused = TimeGUI::IsWindowFocused(TimeGUIFocusedFlags_ChildWindows) ||
                        TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_ChildWindows);

    // ── Top Submode Navigation Header ──────────────────────────────────────────
    TimeGUI::BeginChild("##SubmodeNavHeader", TEVector2(0, 38), false, TimeGUIWindowFlags_NoScrollbar);

    TEVector4 activeCol(0.20f, 0.45f, 0.85f, 1.0f);
    TEVector4 inactiveCol(0.18f, 0.18f, 0.22f, 1.0f);

    for (int i = 0; i < (int)m_SpriteMode->m_Submodes.size(); i++)
    {
        const auto &submode = m_SpriteMode->m_Submodes[i];
        if (!submode)
            continue;

        bool isActive = (m_SpriteMode->m_ActiveSubmodeIndex == i);
        TimeGUI::PushStyleColor(TimeGUICol_Button, isActive ? activeCol : inactiveCol);

        TEString btnText = TEString(submode->GetIcon()) + " " + submode->GetName();
        if (TimeGUI::Button(btnText.c_str(), TEVector2(140, 30)))
        {
            if (m_SpriteMode->m_ActiveSubmodeIndex != i)
            {
                if (m_SpriteMode->m_ActiveSubmodeIndex >= 0 &&
                    m_SpriteMode->m_ActiveSubmodeIndex < (int)m_SpriteMode->m_Submodes.size())
                {
                    m_SpriteMode->m_Submodes[m_SpriteMode->m_ActiveSubmodeIndex]->OnExit(m_SpriteMode.get());
                }
                m_SpriteMode->m_ActiveSubmodeIndex = i;
                submode->OnEnter(m_SpriteMode.get());
            }
        }
        TimeGUI::PopStyleColor();
        TimeGUI::SameLine();
    }

    // Right-aligned Export Action
    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 130);
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.15f, 0.6f, 0.3f, 1.0f));
    if (TimeGUI::Button("Export PNG", TEVector2(110, 30)))
    {
        m_SpriteMode->m_ShowExportPopup = true;
    }
    TimeGUI::PopStyleColor();

    TimeGUI::EndChild();
    TimeGUI::Separator();

    // ── Active Submode Body Rendering ──────────────────────────────────────────
    if (m_SpriteMode->m_ActiveSubmodeIndex >= 0 &&
        m_SpriteMode->m_ActiveSubmodeIndex < (int)m_SpriteMode->m_Submodes.size())
    {
        m_SpriteMode->m_Submodes[m_SpriteMode->m_ActiveSubmodeIndex]->OnTimeGUIRender(this, m_SpriteMode.get());
    }

    TimeGUI::End();
    TimeGUI::PopStyleVar(3);
}

void SpriteEditorLayer::OnEvent(Event &event) {}

bool SpriteEditorLayer::OnShortcut(const TEString &shortcutId)
{
    if (m_SpriteMode)
    {
        return m_SpriteMode->OnShortcut(shortcutId);
    }
    return false;
}

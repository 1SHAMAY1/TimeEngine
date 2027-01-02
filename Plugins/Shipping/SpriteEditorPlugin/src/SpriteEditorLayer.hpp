#pragma once

#include "PreRequisites.h"
#include "Events/Event.h"
#include "Time/Timestep.hpp"

class SpriteMode;

class SpriteEditorLayer
{
public:
    SpriteEditorLayer(const TEString &name = "SpriteEditorLayer");
    ~SpriteEditorLayer();

    void OnAttach();
    void OnDetach();
    void OnUpdate(Timestep ts);
    void OnTimeGUIRender();
    void OnEvent(Event &event);

    bool OnShortcut(const TEString &shortcutId);

    SpriteMode *GetSpriteMode() const { return m_SpriteMode.get(); }

private:
    TEScope<SpriteMode> m_SpriteMode;
    bool m_IsStudioFocused = false;
};

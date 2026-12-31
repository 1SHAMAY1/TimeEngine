#pragma once
#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "TimeGUI.hpp"

class EditorLayer;

class TE_API ViewportContextMenu
{
public:
    ViewportContextMenu(EditorLayer *editor = nullptr);
    ~ViewportContextMenu() = default;

    void OnTimeGUIRender();
    void OnTimeGUIRender(EditorLayer *editor);

    static void OpenAt(const TEVector2 &screenPos, Entity hoveredEntity = Entity());
    static bool IsOpen();
    static void Close();

    void SetEditor(EditorLayer *editor) { m_Editor = editor; }

private:
    EditorLayer *m_Editor = nullptr;
    static bool s_IsOpen;
    static bool s_ShouldOpen;
    static TEVector2 s_SpawnPos;
    static Entity s_TargetEntity;
};

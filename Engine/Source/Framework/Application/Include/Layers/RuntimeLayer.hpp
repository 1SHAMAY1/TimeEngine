#pragma once

#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "Events/ApplicationEvent.h"
#include "Events/KeyEvent.h"
#include "Events/MouseEvent.h"
#include "Scene.hpp"
#include "Renderer2D.hpp"

class TE_API RuntimeLayer
{
public:
    RuntimeLayer(const TEString &scenePath = "", const TEString &name = "RuntimeLayer");
    ~RuntimeLayer();

    static AppScreenComponent BuildScreen(TERef<RuntimeLayer> self = nullptr);

    void OnAttach();
    void OnDetach();
    void OnUpdate(Timestep ts);
    void OnExtractRenderWorld();
    void OnRender();
    void OnTimeGUIRender();
    void OnEvent(Event &event);

    TERef<Scene> GetActiveScene() const { return m_ActiveScene; }

private:
    TEString m_Name;
    TEString m_ScenePath;
    TERef<Scene> m_ActiveScene;
    TERef<Renderer2D> m_Renderer2D;

    float m_CameraZoom = 10.0f;
    TEVector m_CameraPosition = {0.0f, 0.0f, 0.0f};
};

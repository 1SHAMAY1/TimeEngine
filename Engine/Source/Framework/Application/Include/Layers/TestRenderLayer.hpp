#pragma once

#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "Renderer2D.hpp"
#include "Events/ApplicationEvent.h"
#include "Events/KeyEvent.h"

class TE_API TestRenderLayer
{
public:
    TestRenderLayer(const TEString &name = "TestRenderLayer");
    ~TestRenderLayer();

    static AppScreenComponent BuildScreen(TERef<TestRenderLayer> self = nullptr);

    void OnAttach();
    void OnDetach();
    void OnUpdate(Timestep ts);
    void OnRender();
    void OnTimeGUIRender();
    void OnEvent(Event &event);

private:
    TEString m_Name;
    TERef<Renderer2D> m_Renderer2D;
    float m_Rotation = 0.0f;
};

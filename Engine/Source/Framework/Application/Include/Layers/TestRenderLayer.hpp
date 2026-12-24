#pragma once

#include "PreRequisites.h"
#include "Layers/Layer.hpp"
#include "Renderer2D.hpp"
#include "Events/ApplicationEvent.h"
#include "Events/KeyEvent.h"

class TE_API TestRenderLayer : public Layer
{
public:
    TestRenderLayer(const TEString &name = "TestRenderLayer");
    virtual ~TestRenderLayer() override;

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(Timestep ts) override;
    virtual void OnRender() override;
    virtual void OnTimeGUIRender() override;
    virtual void OnEvent(Event &event) override;

private:
    TERef<Renderer2D> m_Renderer2D;
    float m_Rotation = 0.0f;
};

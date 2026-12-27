#pragma once

#include "PreRequisites.h"
#include "Time/Timestep.hpp"

class TE_API Layer : public TEEnableSharedFromThis<Layer>
{
public:
    Layer(const TEString &name = "Layer");
    virtual ~Layer();

    virtual void OnAttach();
    virtual void OnDetach();
    virtual void OnUpdate(Timestep ts);
    virtual void OnExtractRenderWorld() {}
    virtual void OnRender();
    virtual void OnTimeGUIRender();
    virtual void OnEvent(class Event &event);

    void DockTo(bool padding = false);

    inline const TEString &GetName() const { return m_DebugName; }

protected:
    TEString m_DebugName;
};

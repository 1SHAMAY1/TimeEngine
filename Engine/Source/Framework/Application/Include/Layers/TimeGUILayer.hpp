#pragma once

#include "PreRequisites.h"
#include "AppWorld.hpp"

class TE_API TimeGUILayer
{
public:
    TimeGUILayer(const TEString &name = "TimeGUILayer");
    ~TimeGUILayer();

    static AppScreenComponent BuildScreen(TERef<TimeGUILayer> self = nullptr);

    void OnAttach();
    void OnDetach();
    void OnEvent(Event &e);
    void OnTimeGUIRender();

    void Begin();
    void *End();

private:
    TEString m_Name;
    bool m_Initialized = false;
};

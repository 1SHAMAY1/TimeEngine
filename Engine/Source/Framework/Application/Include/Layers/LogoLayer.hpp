#pragma once

#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "GameplayUtils.hpp"
#include "TimeGUI.hpp"

struct TEVector2;
class Texture;

DECLARE_MULTICAST_DELEGATE(OnLogoFinished)

class TE_API LogoLayer
{
public:
    LogoLayer(const TEString &name = "LogoLayer");
    ~LogoLayer();

    static AppScreenComponent BuildScreen(TERef<LogoLayer> self = nullptr);

    void OnAttach();
    void OnDetach();
    void OnTimeGUIRender();

    OnLogoFinished LogoFinishedDelegate;

private:
    void OnLoadingComplete();

private:
    TEString m_Name;
    float m_ElapsedTime = 0.0f;
    float m_LastLogTime = 0.0f;
    float m_Progress = 0.0f;
    TEString m_StatusText = "Initializing TimeEngine Systems...";
    TERef<Texture> m_LogoIcon;
    bool m_PluginsLoaded = false;
    bool m_ShouldClose = false;
    bool m_ShouldBroadcast = false;
    bool m_IsBeingRemoved = false;
};

#include "PreRequisites.h"
#include "Layers/LogoLayer.hpp"
#include "Application.hpp"
#include "Log.h"
#include "Plugin/PluginManager.hpp"
#include "MathUtils.hpp"
#include "Texture.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

LogoLayer::LogoLayer(const TEString &name) : m_Name(name), m_ShouldClose(false)
{
    m_StatusText = "Discovering Engine Plugins...";
    PluginManager::StartAsyncLoading();
}

LogoLayer::~LogoLayer() {}

AppScreenComponent LogoLayer::BuildScreen(TERef<LogoLayer> self)
{
    if (!self)
        self = CreateRef<LogoLayer>();

    AppScreenComponent screen;
    screen.Id = "LogoLayer";
    screen.Priority = 0;
    screen.OnAttachFn = [self]() { self->OnAttach(); };
    screen.OnDetachFn = [self]() { self->OnDetach(); };
    screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
    return screen;
}

TE_REGISTER_APP_SCREEN(LogoLayer, "LogoLayer", []() { return LogoLayer::BuildScreen(); })

void LogoLayer::OnAttach()
{
    TE_CORE_INFO("[LogoLayer] OnAttach called. Loading branding icon.");
    const TEString relativeIconPath = "Resources/Branding/TimeEngineIcon.png";
    const TEString absoluteIconPath = PlatformUtils::GetEngineRootDirectory() / relativeIconPath;
    if (TEFileSystem::Exists(relativeIconPath))
        m_LogoIcon = CreateRef<Texture>(relativeIconPath);
    else if (TEFileSystem::Exists(absoluteIconPath))
        m_LogoIcon = CreateRef<Texture>(absoluteIconPath);
    else
        TE_CORE_WARN("[LogoLayer] Branding icon not found at '{0}' or '{1}'.", relativeIconPath.c_str(),
                     absoluteIconPath.c_str());
}

void LogoLayer::OnLoadingComplete()
{
    TE_CORE_INFO("[LogoLayer] OnLoadingComplete fired.");
    m_ShouldBroadcast = true;
    m_ShouldClose = true;
}

void LogoLayer::OnTimeGUIRender()
{
    float dt = TimeGUI::GetDeltaTime();
    if (dt <= 0.0f)
        dt = 0.016f;
    m_ElapsedTime += dt;

    bool shouldLogHeartbeat = (m_ElapsedTime - m_LastLogTime) >= 1.0f;

    if (!m_PluginsLoaded)
    {
        PluginProgressMessage progress;
        while (PluginManager::TryGetAsyncProgress(progress))
        {
            if (progress.TotalCount > 0)
            {
                m_Progress = Clamp(static_cast<float>(progress.LoadedCount) / static_cast<float>(progress.TotalCount),
                                   0.0f, 1.0f);
                m_StatusText = "Loading Plugin: " + progress.PluginName + " [" +
                               TEString::FromInt(static_cast<int>(progress.LoadedCount)) + " of " +
                               TEString::FromInt(static_cast<int>(progress.TotalCount)) + "]";
            }
            else
            {
                m_Progress = 1.0f;
                m_StatusText = "Initializing Core Systems...";
            }

            if (progress.IsComplete)
            {
                m_PluginsLoaded = true;
                m_Progress = 1.0f;
                m_StatusText = "Ready. Launching Workspace...";
                TE_CORE_INFO(
                    TEString::Format("[LogoLayer] Async plugin loading complete! Elapsed: %.2fs", m_ElapsedTime));
                break;
            }
        }

        if (!m_PluginsLoaded && (PluginManager::IsAsyncLoadingComplete() || PluginManager::IsFullyLoaded()))
        {
            m_PluginsLoaded = true;
            m_Progress = 1.0f;
            m_StatusText = "Ready. Launching Workspace...";
            TE_CORE_INFO(
                TEString::Format("[LogoLayer] PluginManager reports fully loaded! Elapsed: %.2fs", m_ElapsedTime));
        }
    }

    if (shouldLogHeartbeat)
    {
        m_LastLogTime = m_ElapsedTime;
        TE_CORE_INFO(TEString::Format("[LogoLayer] Heartbeat | Time: %.2fs | Progress: %.1f%% | Status: %s",
                                      m_ElapsedTime, m_Progress * 100.0f, m_StatusText.c_str()));
    }

    if (!m_PluginsLoaded)
        TimeGUI::RequestRedraw();

    TEVector2 screenPos(0.0f, 0.0f);
    TEVector2 screenSize = TimeGUI::GetDisplaySize();
    TEVector2 center = screenPos + screenSize * 0.5f;

    WindowConfig wcfg;
    wcfg.Pos = screenPos;
    wcfg.Size = screenSize;
    wcfg.NoTitleBar = true;
    wcfg.Collapsible = false;
    wcfg.Dockable = false;
    if (ScopedWindow win{"##LogoLayerWindow", wcfg})
    {
        const UITheme theme = TimeGUI::GetTheme();
        TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();

        drawList.AddRectFilled(screenPos, screenPos + screenSize, theme.Background);

        if (m_LogoIcon && m_LogoIcon->GetRendererID() != 0)
        {
            float iconW = static_cast<float>(m_LogoIcon->GetWidth());
            float iconH = static_cast<float>(m_LogoIcon->GetHeight());
            if (iconW <= 0.0f || iconH <= 0.0f)
            {
                iconW = 130.0f;
                iconH = 130.0f;
            }

            const float maxW = Max(1.0f, screenSize.x * 0.5f);
            const float maxH = Max(1.0f, screenSize.y * 0.5f);
            const float fitScale = Min(1.0f, Min(maxW / iconW, maxH / iconH));
            const TEVector2 halfSize(iconW * fitScale * 0.5f, iconH * fitScale * 0.5f);

            drawList.AddImage(static_cast<TimeGUITextureID>(m_LogoIcon->GetRendererID()), center - halfSize,
                              center + halfSize, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f),
                              TEColor(1.0f, 1.0f, 1.0f, 1.0f));
        }

        float paddingX = 24.0f;
        float textY = screenPos.y + screenSize.y - 32.0f;
        drawList.AddText(TEVector2(screenPos.x + paddingX, textY), m_StatusText, theme.TextMuted);

        int pct = static_cast<int>(m_Progress * 100.0f);
        TEString pctStr = TEString::FromInt(pct) + "%";
        drawList.AddText(TEVector2(screenPos.x + screenSize.x - paddingX - 36.0f, textY), pctStr, theme.TextMuted);

        float barHeight = 4.0f;
        TEVector2 barMin = TEVector2(screenPos.x, screenPos.y + screenSize.y - barHeight);
        TEVector2 barMax = TEVector2(screenPos.x + screenSize.x, screenPos.y + screenSize.y);

        drawList.AddRectFilled(barMin, barMax,
                               TEColor(theme.PanelBg.r, theme.PanelBg.g, theme.PanelBg.b, 0.9f));

        float filledW = screenSize.x * Clamp(m_Progress, 0.0f, 1.0f);
        if (filledW > 0.0f)
        {
            drawList.AddRectFilled(barMin, TEVector2(barMin.x + filledW, barMax.y), theme.Accent);
            drawList.AddLine(TEVector2(barMin.x, barMin.y), TEVector2(barMin.x + filledW, barMin.y),
                             TEColor(theme.AccentHover.r, theme.AccentHover.g, theme.AccentHover.b, 0.7f), 1.5f);
        }
    }

    if (m_PluginsLoaded && !m_ShouldClose && !m_IsBeingRemoved)
        OnLoadingComplete();

    if (m_ShouldBroadcast)
    {
        m_ShouldBroadcast = false;
        TE_CORE_INFO("[LogoLayer] Broadcasting LogoFinishedDelegate...");
        LogoFinishedDelegate.Broadcast();
    }

    if (m_ShouldClose && !m_ShouldBroadcast && !m_IsBeingRemoved)
    {
        TE_CORE_INFO("[LogoLayer] Startup Loading finished. Queueing LogoLayer removal.");
        m_IsBeingRemoved = true;
        Application::Get().QueueRemoveScreen("LogoLayer");
    }
}

void LogoLayer::OnDetach()
{
    TE_CORE_INFO("[LogoLayer] OnDetach called. Cleaning up.");
    m_LogoIcon = nullptr;
    m_ElapsedTime = 0.0f;
    m_LastLogTime = 0.0f;
    m_Progress = 0.0f;
    m_PluginsLoaded = false;
    m_ShouldClose = false;
    m_ShouldBroadcast = false;
    m_IsBeingRemoved = false;
}

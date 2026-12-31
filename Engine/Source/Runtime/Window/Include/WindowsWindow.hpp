#pragma once
#include "IWindow.hpp"

struct GLFWwindow;

class WindowsWindow : public IWindow
{
public:
    WindowsWindow(const WindowProps &props);
    virtual ~WindowsWindow();

    void OnUpdate() override;

    unsigned int GetWidth() const override { return m_Data.Width; }
    unsigned int GetHeight() const override { return m_Data.Height; }

    void SetEventCallback(const EventCallbackFn &callback) override { m_Data.EventCallback = callback; }
    void SetVSyncMode(EVSyncMode mode) override;
    EVSyncMode GetVSyncMode() const override;

    void *GetNativeWindow() const override { return m_Window; }

    void ShowWindow() override;
    bool IsVisible() const override;

    void *GetGLLoaderFunction() const;

private:
    virtual void Init(const WindowProps &props);
    virtual void Shutdown();

    GLFWwindow *m_Window;

    struct WindowData
    {
        TEString Title;
        unsigned int Width, Height;
        EVSyncMode VSyncMode = EVSyncMode::Off;

        EventCallbackFn EventCallback;
    };

    WindowData m_Data;
};

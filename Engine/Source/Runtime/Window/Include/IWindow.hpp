#pragma once

#include "Events/Event.h"
#include "PreRequisites.h"

struct WindowProps
{
    TEString Title;
    unsigned int Width;
    unsigned int Height;
    unsigned int MinWidth;
    unsigned int MinHeight;

    WindowProps(const TEString &title = "Time Engine", unsigned int width = 1280, unsigned int height = 720,
                unsigned int minWidth = 640, unsigned int minHeight = 480)
        : Title(title), Width(width), Height(height), MinWidth(minWidth), MinHeight(minHeight)
    {
    }
};

class IWindow
{
public:
    using EventCallbackFn = TEFunction<void(Event &)>;

    virtual ~IWindow() = default;

    virtual void OnUpdate() = 0;

    virtual unsigned int GetWidth() const = 0;
    virtual unsigned int GetHeight() const = 0;

    virtual void SetEventCallback(const EventCallbackFn &callback) = 0;
    virtual void SetVSync(bool enabled) = 0;
    virtual bool IsVSync() const = 0;

    virtual void *GetNativeWindow() const = 0;

    virtual void ShowWindow() = 0;
    virtual bool IsVisible() const = 0;

    virtual void *GetGLLoaderFunction() const = 0;

    static void Terminate();
    static void *GetCurrentContext();
    static void MakeContextCurrent(void *context);
    static void SwapBuffers(void *nativeWindow);
    static void *GetProcAddressFunction();

    static TEScope<IWindow> Create(const WindowProps &props = WindowProps());
};

#pragma once
#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "IWindow.hpp"
#include "Shader.hpp"
#include "VertexArray.hpp"
#include "VertexBuffer.hpp"
#include "IndexBuffer.hpp"
#include "Time/Timestep.hpp"
#include "IGame.hpp"
#include "Video/Include/VideoRecorderTypes.hpp"

class TimeGUILayer;

class TE_API Application
{
public:
    Application();
    virtual ~Application();

    void Run();
    void Close();
    void ForceClose() { m_Running = false; }
    bool IsRunning() const { return m_Running; }

    virtual void OnUpdate(Timestep ts = Timestep()) { (void)ts; }

    void PushScreen(AppScreenComponent screen);
    bool PopScreen(const TEString &id);
    void QueueAddScreen(AppScreenComponent screen);
    void QueueRemoveScreen(const TEString &id);
    bool PushRegisteredScreen(const TEString &id);
    bool QueueRegisteredScreen(const TEString &id);

    static bool HasInstance() { return s_Instance != nullptr; }
    static Application &Get() { return *s_Instance; }
    bool HasWindow() const { return m_Window != nullptr; }
    IWindow &GetWindow() const { return *m_Window; }
    AppWorld &GetAppWorld() { return AppWorld::Get(); }
    const AppWorld &GetAppWorld() const { return AppWorld::Get(); }

    void SetGame(TEScope<class IGame> game) { m_Game = TEMove(game); }
    class IGame *GetGame() const { return m_Game.get(); }

    using ViewportReadbackFn = TEFunction<bool(TEArray<uint8> &outRGBA, uint32_t &outWidth, uint32_t &outHeight)>;

    void SetViewportReadbackProvider(ViewportReadbackFn fn) { m_ViewportReadbackFn = TEMove(fn); }

    void SetCaptureUI(const TEString &outPath, uint32_t frames = 5, bool viewportOnly = false)
    {
        m_CaptureUIPath = outPath;
        m_CaptureUIFrames = (frames > 0) ? frames : 1;
        m_CaptureUIFrameCount = 0;
        m_CaptureUIViewportOnly = viewportOnly;
        m_IsHeadlessCapture = !outPath.IsEmpty();
    }

    /** Keeps the native window hidden (no screen flash) for offscreen/automated captures. */
    void SetHeadless(bool headless) { m_IsHeadlessCapture = headless; }

    /** Queues a one-shot PNG screenshot (optionally cropped in logical/pixel top-left coords) on the Render Thread. */
    void RequestScreenshot(const TEString &outPath, int32_t cropX = 0, int32_t cropY = 0, int32_t cropW = 0,
                           int32_t cropH = 0)
    {
        m_PendingScreenshotPath = outPath;
        m_PendingScreenshotViewportOnly = false;
        m_PendingScreenshotCropX = cropX;
        m_PendingScreenshotCropY = cropY;
        m_PendingScreenshotCropW = cropW;
        m_PendingScreenshotCropH = cropH;
    }

    /** Queues a one-shot PNG screenshot of the clean offscreen scene viewport framebuffer on the Render Thread. */
    void RequestViewportScreenshot(const TEString &outPath)
    {
        m_PendingScreenshotPath = outPath;
        m_PendingScreenshotViewportOnly = true;
        m_PendingScreenshotCropX = 0;
        m_PendingScreenshotCropY = 0;
        m_PendingScreenshotCropW = 0;
        m_PendingScreenshotCropH = 0;
    }

    void SetExitCode(int32_t code) { m_ExitCode = code; }
    int32_t GetExitCode() const { return m_ExitCode; }

    /** Requests Play-in-Editor to start automatically once the scene finishes loading. */
    void SetAutoPlay(bool autoPlay) { m_AutoPlay = autoPlay; }
    bool IsAutoPlayRequested() const { return m_AutoPlay; }

    /** Configures continuous frame recording to outPath at target fps via VideoRecorder. */
    void SetRecordOutput(const TEString &outPath, uint32_t fps = 60, bool headless = false, bool viewportOnly = false,
                         EVideoBackend backend = EVideoBackend::Auto)
    {
        m_RecordOutputPath = outPath;
        m_RecordFps = (fps > 0) ? fps : 60;
        m_RecordViewportOnly = viewportOnly;
        m_RecordBackend = backend;
        m_RecordStopRequested = false;
        if (headless && !outPath.IsEmpty())
            m_IsHeadlessCapture = true;
    }
    void StopRecording()
    {
        m_RecordStopRequested = true;
        m_RecordOutputPath.Clear();
    }
    bool IsRecording() const { return !m_RecordOutputPath.IsEmpty() && !m_RecordStopRequested; }
    bool IsRecordingViewportOnly() const { return m_RecordViewportOnly; }
    const TEString &GetRecordOutputPath() const { return m_RecordOutputPath; }
    uint32_t GetRecordFps() const { return m_RecordFps; }

    /** Exits the application loop automatically after N frames when > 0. */
    void SetQuitAfterFrames(uint32_t frames) { m_QuitAfterFrames = frames; }
    uint32_t GetQuitAfterFrames() const { return m_QuitAfterFrames; }

private:
    TEScope<class IGame> m_Game;
    TEScope<IWindow> m_Window;
    bool m_Running;

    // Always present in layout so sizeof(Application) is ABI-identical whether or not client defines TE_EDITOR
    TERef<TimeGUILayer> m_TimeGUILayer;
    TERef<class Renderer2D> m_DefaultSceneRenderer;

    static Application *s_Instance;
    float m_LastFrameTime = 0.0f;

    TEString m_CaptureUIPath;
    uint32_t m_CaptureUIFrames = 5;
    uint32_t m_CaptureUIFrameCount = 0;
    bool m_CaptureUIViewportOnly = false;
    bool m_IsHeadlessCapture = false;
    TEString m_PendingScreenshotPath;
    bool m_PendingScreenshotViewportOnly = false;
    int32_t m_PendingScreenshotCropX = 0;
    int32_t m_PendingScreenshotCropY = 0;
    int32_t m_PendingScreenshotCropW = 0;
    int32_t m_PendingScreenshotCropH = 0;
    ViewportReadbackFn m_ViewportReadbackFn;
    int32_t m_ExitCode = 0;
    bool m_AutoPlay = false;
    TEString m_RecordOutputPath;
    uint32_t m_RecordFps = 60;
    bool m_RecordViewportOnly = false;
    bool m_RecordStopRequested = false;
    EVideoBackend m_RecordBackend = EVideoBackend::Auto;
    TEScope<class VideoRecorder> m_VideoRecorder;
    TEArray<uint8> m_RecordPixels;
    TEArray<uint8> m_RecordFrameScratch;
    uint32_t m_QuitAfterFrames = 0;
    uint32_t m_TotalFramesRendered = 0;

    unsigned int I_IndexBuffer, I_VertexArray, I_VertexBuffer, I_ShaderProgram;
    TEScope<VertexBuffer> m_VertexBuffer;
    TEScope<VertexArray> m_VertexArray;
    TEScope<IndexBuffer> m_IndexBuffer;
    TEScope<Shader> m_Shader;
};

// To be defined by the client (e.g., TimeEditor app)
TEScope<Application> CreateApplication(int argc, char **argv);

#pragma once
#include "PreRequisites.h"
#include "Layers/LayerStack.hpp"
#include "IWindow.hpp"
#include "Shader.hpp"
#include "VertexArray.hpp"
#include "VertexBuffer.hpp"
#include "IndexBuffer.hpp"
#include "Time/Timestep.hpp"
#include "IGame.hpp"

class Layer;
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

    void PushLayer(TERef<Layer> layer);
    void PushOverlay(TERef<Layer> overlay);
    void PopLayer(TERef<Layer> layer);
    void PopOverlay(TERef<Layer> overlay);
    void MarkLayerForRemoval(TERef<Layer> layer);
    void MarkOverlayForRemoval(TERef<Layer> layer);

    // Deferred layer addition methods
    void MarkLayerForAddition(TERef<Layer> layer);
    void MarkOverlayForAddition(TERef<Layer> overlay);
    void ProcessDeferredAdditions();

    static bool HasInstance() { return s_Instance != nullptr; }
    static Application &Get() { return *s_Instance; }
    bool HasWindow() const { return m_Window != nullptr; }
    IWindow &GetWindow() const { return *m_Window; }
    const LayerStack &GetLayerStack() const { return m_LayerStack; }

    void SetGame(TEScope<class IGame> game) { m_Game = TEMove(game); }
    class IGame *GetGame() const { return m_Game.get(); }

    void SetCaptureUI(const TEString &outPath, uint32_t frames = 5)
    {
        m_CaptureUIPath = outPath;
        m_CaptureUIFrames = (frames > 0) ? frames : 1;
        m_CaptureUIFrameCount = 0;
        m_IsHeadlessCapture = !outPath.IsEmpty();
    }

    /** Keeps the native window hidden (no screen flash) for offscreen/automated captures. */
    void SetHeadless(bool headless) { m_IsHeadlessCapture = headless; }

    /** Queues a one-shot PNG screenshot to be captured on the Render Thread at the end of the current frame. */
    void RequestScreenshot(const TEString &outPath) { m_PendingScreenshotPath = outPath; }

    /** Requests Play-in-Editor to start automatically once the scene finishes loading. */
    void SetAutoPlay(bool autoPlay) { m_AutoPlay = autoPlay; }
    bool IsAutoPlayRequested() const { return m_AutoPlay; }

    /** Configures continuous frame recording to outPath at target fps via VideoRecorder. */
    void SetRecordOutput(const TEString &outPath, uint32_t fps = 60, bool headless = false)
    {
        m_RecordOutputPath = outPath;
        m_RecordFps = (fps > 0) ? fps : 60;
        if (headless && !outPath.IsEmpty())
            m_IsHeadlessCapture = true;
    }
    const TEString &GetRecordOutputPath() const { return m_RecordOutputPath; }
    uint32_t GetRecordFps() const { return m_RecordFps; }

    /** Exits the application loop automatically after N frames when > 0. */
    void SetQuitAfterFrames(uint32_t frames) { m_QuitAfterFrames = frames; }
    uint32_t GetQuitAfterFrames() const { return m_QuitAfterFrames; }

private:
    TEScope<class IGame> m_Game;
    TEScope<IWindow> m_Window;
    bool m_Running;

    LayerStack m_LayerStack;
    // Always present in layout so sizeof(Application) is ABI-identical whether or not client defines TE_EDITOR
    TERef<TimeGUILayer> m_TimeGUILayer;

    // Deferred layer addition
    TEArray<TERef<Layer>> m_LayersToAdd;
    TEArray<TERef<Layer>> m_OverlaysToAdd;
    TERef<class Renderer2D> m_DefaultSceneRenderer;

    static Application *s_Instance;
    float m_LastFrameTime = 0.0f;

    TEString m_CaptureUIPath;
    uint32_t m_CaptureUIFrames = 5;
    uint32_t m_CaptureUIFrameCount = 0;
    bool m_IsHeadlessCapture = false;
    TEString m_PendingScreenshotPath;
    bool m_AutoPlay = false;
    TEString m_RecordOutputPath;
    uint32_t m_RecordFps = 60;
    TEScope<class VideoRecorder> m_VideoRecorder;
    TEArray<uint8> m_RecordPixels;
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

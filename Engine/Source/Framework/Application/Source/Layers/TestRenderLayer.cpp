#include "PreRequisites.h"
#include "Layers/TestRenderLayer.hpp"
#include "Application.hpp"
#include "KeyCodes.hpp"
#include "Log.h"
#include "RenderCommand.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"

TestRenderLayer::TestRenderLayer(const TEString &name) : m_Name(name) {}

TestRenderLayer::~TestRenderLayer() {}

AppScreenComponent TestRenderLayer::BuildScreen(TERef<TestRenderLayer> self)
{
    if (!self)
        self = CreateRef<TestRenderLayer>();

    AppScreenComponent screen;
    screen.Id = "TestRenderLayer";
    screen.Priority = 20;
    screen.OnAttachFn = [self]() { self->OnAttach(); };
    screen.OnDetachFn = [self]() { self->OnDetach(); };
    screen.OnUpdateFn = [self](Timestep ts) { self->OnUpdate(ts); };
    screen.OnRenderFn = [self]() { self->OnRender(); };
    screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
    screen.OnEventFn = [self](Event &e) { self->OnEvent(e); };
    return screen;
}

TE_REGISTER_APP_SCREEN(TestRenderLayer, "TestRenderLayer", []() { return TestRenderLayer::BuildScreen(); })

void TestRenderLayer::OnAttach() { TE_CORE_INFO("TestRenderLayer::OnAttach initialized."); }

void TestRenderLayer::OnDetach()
{
    TE_CORE_INFO("TestRenderLayer::OnDetach.");
    m_Renderer2D = nullptr;
}

void TestRenderLayer::OnUpdate(Timestep ts)
{
    float dt = ts.GetSeconds();
    if (dt <= 0.0f || dt > 0.05f)
        dt = 0.016f;

    m_Rotation += dt * 1.5f;
    if (m_Rotation > 6.2831853f)
        m_Rotation -= 6.2831853f;
}

void TestRenderLayer::OnRender()
{
    if (!m_Renderer2D)
        m_Renderer2D = Renderer2D::Create();

    if (!m_Renderer2D)
        return;

    Application &app = Application::Get();
    uint32_t width = app.GetWindow().GetWidth();
    uint32_t height = app.GetWindow().GetHeight();
    if (width == 0 || height == 0)
    {
        width = 1280;
        height = 720;
    }

    float halfW = static_cast<float>(width) * 0.5f;
    float halfH = static_cast<float>(height) * 0.5f;
    TEMatrix4 viewProjection = TEMatrix4::Ortho(-halfW, halfW, -halfH, halfH, -1000.0f, 1000.0f);

    m_Renderer2D->BeginFrame(viewProjection);

    // 1. Rotating Quads
    m_Renderer2D->DrawRotatedQuad(TEVector2(-250.0f, 0.0f), TEVector2(140.0f, 140.0f), m_Rotation,
                                  TEColor(0.2f, 0.8f, 1.0f, 1.0f));
    m_Renderer2D->DrawRotatedQuad(TEVector2(-250.0f, 0.0f), TEVector2(70.0f, 70.0f), -m_Rotation * 2.0f,
                                  TEColor(1.0f, 0.9f, 0.2f, 1.0f));

    // 2. Static Center Quad
    m_Renderer2D->DrawQuad(TEVector2(0.0f, 0.0f), TEVector2(100.0f, 100.0f), TEColor(1.0f, 0.5f, 0.1f, 1.0f));

    // 3. Rotating Triangle
    float r = 90.0f;
    TEVector2 triCenter(250.0f, 0.0f);
    TEVector2 p1 = triCenter + TEVector2(Cos(m_Rotation) * r, Sin(m_Rotation) * r);
    TEVector2 p2 = triCenter + TEVector2(Cos(m_Rotation + 2.0943951f) * r, Sin(m_Rotation + 2.0943951f) * r);
    TEVector2 p3 = triCenter + TEVector2(Cos(m_Rotation + 4.1887902f) * r, Sin(m_Rotation + 4.1887902f) * r);
    m_Renderer2D->DrawTriangle(p1, p2, p3, TEColor(0.9f, 0.2f, 0.3f, 1.0f));

    // 4. Circles
    m_Renderer2D->DrawCircle(TEVector2(0.0f, 200.0f), 60.0f, TEColor(0.3f, 0.9f, 0.4f, 1.0f));
    m_Renderer2D->DrawCircleOutline(TEVector2(0.0f, -200.0f), 60.0f, 4.0f, TEColor(0.9f, 0.9f, 0.2f, 1.0f));

    // 5. Lines
    m_Renderer2D->DrawLine(TEVector2(-halfW + 40.0f, -halfH + 40.0f), TEVector2(halfW - 40.0f, halfH - 40.0f), 3.0f,
                           TEColor(0.5f, 0.5f, 0.5f, 0.7f));
    m_Renderer2D->DrawLine(TEVector2(-halfW + 40.0f, halfH - 40.0f), TEVector2(halfW - 40.0f, -halfH + 40.0f), 3.0f,
                           TEColor(0.8f, 0.3f, 0.9f, 0.7f));

    m_Renderer2D->EndFrame();
    m_Renderer2D->Flush();
}

void TestRenderLayer::OnTimeGUIRender() {}

void TestRenderLayer::OnEvent(Event &event) { (void)event; }

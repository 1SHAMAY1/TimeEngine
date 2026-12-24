#include "PreRequisites.h"
#include "ForgeUIAPI.hpp"
#include "Log.h"
#include "Input.hpp"
#include "RendererContext.hpp"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Font/ForgeDefaultFontData.h"
#include "ForgeUI/Core/ForgeTypes.h"
#include "ForgeUI/Core/ForgeTheme.h"
#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/Render/ForgeDrawList.h"
#include "ForgeUI/Backend/ForgeBackend_Null.h"
#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#include "ForgeUI/Platform/ForgePlatform_GLFW.h"
#include <algorithm>

// Local TimeGUI enum mirrors (keeps strict one-way TimeGUI -> UIAPI -> Backend isolation)
static constexpr int kForgeVar_WindowPadding = 2;
static constexpr int kForgeVar_WindowRounding = 3;
static constexpr int kForgeVar_ChildRounding = 7;
static constexpr int kForgeVar_FramePadding = 11;
static constexpr int kForgeVar_FrameRounding = 12;
static constexpr int kForgeVar_ItemSpacing = 14;
static constexpr int kForgeWin_NoTitleBar = 1 << 0;
static constexpr int kForgeWin_NoBackground = 1 << 7;
static constexpr int kForgeWin_MenuBar = 1 << 10;
static constexpr int kForgeCond_FirstUseEver = 1 << 2;
static constexpr int kForgeCond_Appearing = 1 << 3;
static constexpr int kForgeCfg_NavEnableKeyboard = 1 << 0;
static constexpr int kForgeCfg_DockingEnable = 1 << 7;

// -------------------------------------------------------------------------
// Helper Conversions (Strictly Local)
// -------------------------------------------------------------------------
static inline forge::ForgeVec2 ToForgeVec2(const TEVector2 &v) { return forge::ForgeVec2(v.x, v.y); }
static inline TEVector2 FromForgeVec2(const forge::ForgeVec2 &v) { return TEVector2(v.x, v.y); }
static inline forge::ForgeVec4 ToForgeVec4(const TEVector4 &v) { return forge::ForgeVec4(v.x, v.y, v.z, v.w); }
static inline forge::ForgeColor ToForgeColor(const TEColor &c) { return forge::ForgeColor(c.r, c.g, c.b, c.a); }
static inline uint32_t ToRGBA(const TEColor &c) { return forge::ForgeColor(c.r, c.g, c.b, c.a).ToRGBA8(); }
static inline uint32_t ToRGBA(const TEVector4 &c) { return forge::ForgeColor(c.x, c.y, c.z, c.w).ToRGBA8(); }

bool ForgeUIAPI::Init(void *nativeWindow)
{
    if (m_Initialized)
    {
        TE_CORE_WARN("ForgeUIAPI: already initialized.");
        return true;
    }

    m_NativeWindow = nativeWindow;
    m_Context = static_cast<void *>(forge::CreateContext());

    if (!m_Context)
    {
        TE_CORE_ERROR("ForgeUIAPI: forge::CreateContext() returned nullptr.");
        return false;
    }

    forge::SetCurrentContext(static_cast<forge::ForgeContext *>(m_Context));

    // Initialize neutral dark slate defaults in m_Style so unset slots never turn white/black
    m_Style.WindowRounding = 4.0f;
    m_Style.ChildRounding = 4.0f;
    m_Style.FrameRounding = 4.0f;
    m_Style.PopupRounding = 4.0f;
    m_Style.TabRounding = 4.0f;
    m_Style.FramePadding = TEVector2(10.0f, 6.0f);
    m_Style.ItemSpacing = TEVector2(8.0f, 6.0f);
    m_Style.WindowPadding = TEVector2(10.0f, 8.0f);
    for (int i = 0; i < UIStyleCol_COUNT; ++i)
        m_Style.Colors[i] = TEColor(0.0f, 0.0f, 0.0f, 0.0f);
    m_Style.Colors[UIStyleCol_Text] = TEColor(0.95f, 0.96f, 0.98f, 1.0f);
    m_Style.Colors[UIStyleCol_TextDisabled] = TEColor(0.55f, 0.58f, 0.65f, 1.0f);
    m_Style.Colors[UIStyleCol_WindowBg] = TEColor(0.118f, 0.125f, 0.141f, 1.0f);
    m_Style.Colors[UIStyleCol_ChildBg] = TEColor(0.0f, 0.0f, 0.0f, 0.0f);
    m_Style.Colors[UIStyleCol_Border] = TEColor(0.24f, 0.27f, 0.32f, 0.55f);
    m_Style.Colors[UIStyleCol_MenuBarBg] = TEColor(0.095f, 0.105f, 0.120f, 1.0f);
    m_Style.Colors[UIStyleCol_FrameBg] = TEColor(0.118f, 0.129f, 0.153f, 1.0f);
    m_Style.Colors[UIStyleCol_FrameBgHovered] = TEColor(0.165f, 0.184f, 0.220f, 1.0f);
    m_Style.Colors[UIStyleCol_FrameBgActive] = TEColor(0.196f, 0.220f, 0.263f, 1.0f);
    m_Style.Colors[UIStyleCol_TitleBg] = TEColor(0.095f, 0.105f, 0.120f, 1.0f);
    m_Style.Colors[UIStyleCol_TitleBgActive] = TEColor(0.12f, 0.13f, 0.155f, 1.0f);
    m_Style.Colors[UIStyleCol_Button] = TEColor(0.165f, 0.180f, 0.208f, 1.0f);
    m_Style.Colors[UIStyleCol_ButtonHovered] = TEColor(0.24f, 0.29f, 0.37f, 1.0f);
    m_Style.Colors[UIStyleCol_ButtonActive] = TEColor(0.15f, 0.20f, 0.28f, 1.0f);
    m_Style.Colors[UIStyleCol_Separator] = TEColor(0.30f, 0.33f, 0.38f, 0.55f);
    m_Style.Colors[UIStyleCol_Tab] = TEColor(0.12f, 0.13f, 0.15f, 1.0f);
    m_Style.Colors[UIStyleCol_TabHovered] = TEColor(0.16f, 0.18f, 0.22f, 1.0f);
    m_Style.Colors[UIStyleCol_TabSelected] = TEColor(0.18f, 0.21f, 0.26f, 1.0f);

    m_IO.ConfigFlags |= kForgeCfg_NavEnableKeyboard | kForgeCfg_DockingEnable;
    m_Initialized = true;
    TE_CORE_INFO("ForgeUIAPI: initialized.");
    return true;
}

void ForgeUIAPI::Shutdown()
{
    if (!m_Initialized)
        return;

    if (m_RenderInitialized)
        ShutdownRenderBackend();

    if (m_Context)
    {
        forge::DestroyContext(static_cast<forge::ForgeContext *>(m_Context));
        m_Context = nullptr;
    }

    m_Initialized = false;
    TE_CORE_INFO("ForgeUIAPI: shut down.");
}

static const uint8_t s_ForgeFont5x7[96][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x04, 0x04, 0x04, 0x04, 0x00, 0x04, 0x00},
    {0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A},
    {0x04, 0x1E, 0x05, 0x0E, 0x14, 0x0F, 0x04}, {0x12, 0x15, 0x12, 0x08, 0x09, 0x15, 0x09},
    {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}, {0x06, 0x06, 0x04, 0x00, 0x00, 0x00, 0x00},
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08},
    {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00}, {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x06, 0x06, 0x04}, {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06}, {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00},
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x00}, {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x04},
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00},
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04},
    {0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E}, {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E},
    {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F},
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11},
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D},
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E},
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A},
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04},
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E},
    {0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}, {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E},
    {0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F},
    {0x04, 0x04, 0x02, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x0E, 0x01, 0x0F, 0x11, 0x0F},
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x1E}, {0x00, 0x00, 0x0E, 0x10, 0x10, 0x11, 0x0E},
    {0x01, 0x01, 0x0D, 0x13, 0x11, 0x11, 0x0F}, {0x00, 0x00, 0x0E, 0x11, 0x1F, 0x10, 0x0E},
    {0x06, 0x09, 0x08, 0x1C, 0x08, 0x08, 0x08}, {0x00, 0x00, 0x0F, 0x11, 0x0F, 0x01, 0x0E},
    {0x10, 0x10, 0x16, 0x19, 0x11, 0x11, 0x11}, {0x04, 0x00, 0x0C, 0x04, 0x04, 0x04, 0x0E},
    {0x02, 0x00, 0x06, 0x02, 0x02, 0x12, 0x0C}, {0x10, 0x10, 0x12, 0x14, 0x18, 0x14, 0x12},
    {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x00, 0x00, 0x1A, 0x15, 0x15, 0x11, 0x11},
    {0x00, 0x00, 0x16, 0x19, 0x11, 0x11, 0x11}, {0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E},
    {0x00, 0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10}, {0x00, 0x00, 0x0D, 0x13, 0x0F, 0x01, 0x01},
    {0x00, 0x00, 0x16, 0x19, 0x10, 0x10, 0x10}, {0x00, 0x00, 0x0E, 0x10, 0x0E, 0x01, 0x1E},
    {0x08, 0x08, 0x1C, 0x08, 0x08, 0x09, 0x06}, {0x00, 0x00, 0x11, 0x11, 0x11, 0x13, 0x0D},
    {0x00, 0x00, 0x11, 0x11, 0x11, 0x0A, 0x04}, {0x00, 0x00, 0x11, 0x11, 0x15, 0x15, 0x0A},
    {0x00, 0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11}, {0x00, 0x00, 0x11, 0x11, 0x0F, 0x01, 0x0E},
    {0x00, 0x00, 0x1F, 0x02, 0x04, 0x08, 0x1F}, {0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02},
    {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};

static uint64_t CreateForgeDefaultFontAtlas(forge::IForgeBackend *backend)
{
    if (!backend)
        return 0;

    const uint32_t atlasSize = 512;
    TEArray<uint8_t> pixels;
    pixels.Resize(atlasSize * atlasSize * 4);
    std::fill(pixels.begin(), pixels.end(), static_cast<uint8_t>(0));

    for (int c = 32; c < 127; ++c)
    {
        int row = (c - 32) / 16;
        int col = (c - 32) % 16;
        int gx = col * 32 + 5;
        int gy = row * 32 + 4;

        int fontIdx = c - 32;
        for (int r = 0; r < 7; ++r)
        {
            uint8_t bits = s_ForgeFont5x7[fontIdx][r];
            for (int b = 0; b < 5; ++b)
            {
                bool on = (bits & (1 << (4 - b))) != 0;
                if (on)
                {
                    for (int sy = 0; sy < 3; ++sy)
                    {
                        for (int sx = 0; sx < 3; ++sx)
                        {
                            int px = gx + b * 3 + sx;
                            int py = gy + r * 3 + sy;
                            if (px < static_cast<int>(atlasSize) && py < static_cast<int>(atlasSize))
                            {
                                size_t idx = (py * atlasSize + px) * 4;
                                pixels[idx + 0] = 255;
                                pixels[idx + 1] = 255;
                                pixels[idx + 2] = 255;
                                pixels[idx + 3] = 255;
                            }
                        }
                    }
                }
            }
        }
    }

    return backend->CreateTexture(atlasSize, atlasSize, pixels.Data(), true);
}

bool ForgeUIAPI::InitRenderBackend()
{
    if (m_RenderInitialized)
        return true;

    auto backend = CreateScope<forge::ForgeBackend_OpenGL>();
    if (!backend->Initialize())
    {
        TE_CORE_ERROR("ForgeUIAPI: failed to initialize render backend.");
        return false;
    }

    if (m_Context)
    {
        auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
        if (!ctx->GetFont().GetAtlasTextureHandle())
        {
            const uint32_t atlasSize = forge::kDefaultFontAtlasSize;
            TEArray<uint8_t> pixels;
            pixels.Resize(static_cast<size_t>(atlasSize) * atlasSize * 4u);
            forge::UnpackDefaultFontAtlas(pixels.Data(), atlasSize);
            uint64_t fontAtlasHandle = backend->CreateTexture(atlasSize, atlasSize, pixels.Data(), true);
            ctx->GetFont().SetAtlasTextureHandle(fontAtlasHandle);
            backend->SetTextMode(forge::kDefaultFontIsMSDF ? 1 : 0, forge::kDefaultFontPxRange,
                                 static_cast<float>(atlasSize));
        }
    }

    m_Backend = static_cast<void *>(backend.release());

    m_RenderInitialized = true;
    TE_CORE_INFO("ForgeUIAPI: render backend initialized.");
    return true;
}

void ForgeUIAPI::ShutdownRenderBackend()
{
    if (!m_RenderInitialized)
        return;

    if (m_Backend)
    {
        TEScope<forge::IForgeBackend> backend(static_cast<forge::IForgeBackend *>(m_Backend));
        backend->Shutdown();
        m_Backend = nullptr;
    }

    m_RenderInitialized = false;
}

void ForgeUIAPI::BindThreadContext()
{
    if (m_Context)
        forge::SetCurrentContext(static_cast<forge::ForgeContext *>(m_Context));
}

void ForgeUIAPI::PrepareFrame() { BindThreadContext(); }

void ForgeUIAPI::BeginFrame(uint32_t width, uint32_t height)
{
    BindThreadContext();
    m_Width = width;
    m_Height = height;

    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return;

    ctx->SetRootDimensions(static_cast<float>(width), static_cast<float>(height));
    ctx->BeginFrame();

    // Sync input from TimeEngine Input system AFTER ctx->BeginFrame(), which calls ResetFrameDeltas()
    auto [mx, my] = Input::GetMousePosition();
    auto &input = ctx->GetInput();
    input.mouseDelta.x = mx - input.mousePos.x;
    input.mouseDelta.y = my - input.mousePos.y;
    input.mousePos.x = mx;
    input.mousePos.y = my;

    bool currentLeft = Input::IsMouseButtonPressed(Mouse::ButtonLeft);
    bool currentRight = Input::IsMouseButtonPressed(Mouse::ButtonRight);
    bool currentMiddle = Input::IsMouseButtonPressed(Mouse::ButtonMiddle);

    input.mouseDown[0] = currentLeft;
    input.mouseDown[1] = currentRight;
    input.mouseDown[2] = currentMiddle;

    input.mousePressed[0] = currentLeft && !m_PrevMouseDown[0];
    input.mousePressed[1] = currentRight && !m_PrevMouseDown[1];
    input.mousePressed[2] = currentMiddle && !m_PrevMouseDown[2];

    input.mouseReleased[0] = !currentLeft && m_PrevMouseDown[0];
    input.mouseReleased[1] = !currentRight && m_PrevMouseDown[1];
    input.mouseReleased[2] = !currentMiddle && m_PrevMouseDown[2];

    m_PrevMouseDown[0] = currentLeft;
    m_PrevMouseDown[1] = currentRight;
    m_PrevMouseDown[2] = currentMiddle;

    MouseDelta scroll = Input::GetMouseScrollDelta();
    input.scrollDelta.x = scroll.x;
    input.scrollDelta.y = scroll.y;

    // Sync special keys & printable ASCII characters from TimeEngine Input system
    input.textInputLength = 0;
    input.textInputBuffer[0] = '\0';

    auto pollKeyEdge = [&](int keyCode) -> bool
    {
        if (keyCode < 0 || keyCode >= 512)
            return false;
        bool down = Input::IsKeyPressed(static_cast<KeyCode>(keyCode));
        bool pressed = down && !m_PrevKeys[keyCode];
        m_PrevKeys[keyCode] = down;
        return pressed;
    };

    input.keyBackspace = pollKeyEdge(static_cast<int>(Key::Backspace));
    input.keyDelete = pollKeyEdge(static_cast<int>(Key::Delete));
    input.keyEnter = pollKeyEdge(static_cast<int>(Key::Enter));
    input.keyEscape = pollKeyEdge(static_cast<int>(Key::Escape));
    input.keyTab = pollKeyEdge(static_cast<int>(Key::Tab));

    bool shiftDown = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);

    auto pushChar = [&](char ch)
    {
        if (input.textInputLength + 1 < sizeof(input.textInputBuffer))
        {
            input.textInputBuffer[input.textInputLength++] = ch;
            input.textInputBuffer[input.textInputLength] = '\0';
        }
    };

    // Letters A-Z
    for (int k = static_cast<int>(Key::A); k <= static_cast<int>(Key::Z); ++k)
    {
        if (pollKeyEdge(k))
            pushChar(static_cast<char>(shiftDown ? ('A' + (k - static_cast<int>(Key::A)))
                                                 : ('a' + (k - static_cast<int>(Key::A)))));
    }
    // Digits 0-9
    const char *shiftedDigits = ")!@#$%^&*(";
    for (int k = static_cast<int>(Key::D0); k <= static_cast<int>(Key::D9); ++k)
    {
        if (pollKeyEdge(k))
        {
            int idx = k - static_cast<int>(Key::D0);
            pushChar(shiftDown ? shiftedDigits[idx] : static_cast<char>('0' + idx));
        }
    }
    // Common punctuation & space
    if (pollKeyEdge(static_cast<int>(Key::Space)))
        pushChar(' ');
    if (pollKeyEdge(static_cast<int>(Key::Period)))
        pushChar(shiftDown ? '>' : '.');
    if (pollKeyEdge(static_cast<int>(Key::Comma)))
        pushChar(shiftDown ? '<' : ',');
    if (pollKeyEdge(static_cast<int>(Key::Minus)))
        pushChar(shiftDown ? '_' : '-');
    if (pollKeyEdge(static_cast<int>(Key::Slash)))
        pushChar(shiftDown ? '?' : '/');
    if (pollKeyEdge(static_cast<int>(Key::Backslash)))
        pushChar(shiftDown ? '|' : '\\');
    if (pollKeyEdge(static_cast<int>(Key::Semicolon)))
        pushChar(shiftDown ? ':' : ';');
    if (pollKeyEdge(static_cast<int>(Key::Equal)))
        pushChar(shiftDown ? '+' : '=');

    ++m_FrameCounter;
    m_DockTabsDrawnFrame.Clear();
    m_InMenuBar = false;
    m_InComboPopup = false;

    // Ensure initial clip rect is bounded to [0, width] x [0, height] to avoid driver scissor overflow
    ctx->GetDrawList().PushClipRect(
        forge::ForgeVec4(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)));

    if (m_Backend)
    {
        auto *backend = static_cast<forge::IForgeBackend *>(m_Backend);
        backend->BeginFrame(width, height);
    }
}

void *ForgeUIAPI::EndFrame(uint32_t width, uint32_t height)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return nullptr;

    ctx->GetDrawList().PopClipRect();
    ctx->ComputeLayout(static_cast<float>(width), static_cast<float>(height));
    ctx->EndFrame();
    return &ctx->GetDrawList();
}

void ForgeUIAPI::RenderDrawData(void *drawData)
{
    if (!m_Backend || !drawData)
        return;

    auto *backend = static_cast<forge::IForgeBackend *>(m_Backend);
    auto *drawList = static_cast<forge::ForgeDrawList *>(drawData);
    backend->RenderDrawList(drawList);
    backend->EndFrame();
}

TEVector2 ForgeUIAPI::GetMainViewportPos() { return TEVector2(0.0f, 0.0f); }

TEVector2 ForgeUIAPI::GetMainViewportSize()
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
    {
        float w = ctx->RootWidth();
        float h = ctx->RootHeight();
        return TEVector2(w, h);
    }
    return TEVector2(static_cast<float>(m_Width), static_cast<float>(m_Height));
}

uint32_t ForgeUIAPI::GetMainViewportID() { return 0; }

void *ForgeUIAPI::GetBackgroundDrawList()
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        return &ctx->GetDrawList();
    return nullptr;
}

void *ForgeUIAPI::GetForegroundDrawList()
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        return &ctx->GetDrawList();
    return nullptr;
}

void *ForgeUIAPI::GetWindowDrawList()
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        return &ctx->GetDrawList();
    return nullptr;
}

// -------------------------------------------------------------------------
// Layout Helpers
// -------------------------------------------------------------------------
void ForgeUIAPI::DrawString(float x, float y, unsigned int color, const TEString &text, float fontSize)
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
    {
        ctx->GetFont().AppendTextToDrawList(&ctx->GetDrawList(), text.c_str(), forge::ForgeVec2(x, y), fontSize, color);
    }
}

TEColor ForgeUIAPI::GetEffectiveStyleColor(int idx, const TEColor &fallback) const
{
    for (int i = static_cast<int>(m_StyleColorStack.Size()) - 1; i >= 0; --i)
    {
        if (m_StyleColorStack[i].Key == idx)
            return m_StyleColorStack[i].Value;
    }
    if (idx >= 0 && idx < UIStyleCol_COUNT)
        return m_Style.Colors[idx];
    return fallback;
}

float ForgeUIAPI::GetEffectiveStyleVarFloat(int idx, float fallback) const
{
    for (int i = static_cast<int>(m_StyleVarFloatStack.Size()) - 1; i >= 0; --i)
    {
        if (m_StyleVarFloatStack[i].Key == idx)
            return m_StyleVarFloatStack[i].Value;
    }
    return fallback;
}

TEVector2 ForgeUIAPI::GetEffectiveStyleVarVec2(int idx, const TEVector2 &fallback) const
{
    for (int i = static_cast<int>(m_StyleVarVec2Stack.Size()) - 1; i >= 0; --i)
    {
        if (m_StyleVarVec2Stack[i].Key == idx)
            return m_StyleVarVec2Stack[i].Value;
    }
    return fallback;
}

TEString ForgeUIAPI::StripWindowIdSuffix(const TEString &name) const
{
    int hashIdx = name.Find("##");
    if (hashIdx >= 0)
        return name.Left(static_cast<size_t>(hashIdx));
    return name;
}

uint32_t ForgeUIAPI::FindDockedNodeForWindow(const TEString &name) const
{
    if (const uint32_t *nodePtr = m_DockedWindowToNode.Find(name))
        return *nodePtr;

    int tripleHash = name.Find("###");
    if (tripleHash >= 0)
    {
        TEString idSuffix = name.Mid(static_cast<size_t>(tripleHash + 3));
        if (const uint32_t *nodePtr = m_DockedWindowToNode.Find(idSuffix))
            return *nodePtr;
    }

    TEString stripped = StripWindowIdSuffix(name);
    if (stripped != name)
    {
        if (const uint32_t *nodePtr = m_DockedWindowToNode.Find(stripped))
            return *nodePtr;
    }
    return 0;
}

bool ForgeUIAPI::IsCurrentWindowClippedOut() const
{
    if (m_WindowStack.IsEmpty())
        return false;
    return m_WindowStack.Back().isClippedOut;
}

ForgeUIAPI::WindowLayoutState *ForgeUIAPI::CurrentWindowLayout()
{
    if (m_WindowStack.IsEmpty())
        return nullptr;
    return &m_WindowStack.Back();
}

TEVector2 ForgeUIAPI::AllocateItem(float width, float height)
{
    auto *win = CurrentWindowLayout();
    if (!win)
    {
        m_LastItemMin = {0.0f, 0.0f};
        m_LastItemMax = {width, height};
        m_LastItemSize = {width, height};
        return {0.0f, 0.0f};
    }

    const float itemSpacingY = GetEffectiveStyleVarVec2(kForgeVar_ItemSpacing, {8.0f, 6.0f}).y;
    const float leftX = win->columns.active ? win->columns.startX[win->columns.current] : win->startX;
    TEVector2 itemPos;
    if (win->sameLine)
    {
        itemPos = win->cursor;
        win->lineHeight = Max(win->lineHeight, height);
        win->sameLine = false;
        win->cursor.x = leftX;
        win->cursor.y = itemPos.y + win->lineHeight + itemSpacingY;
    }
    else
    {
        itemPos = win->cursor;
        win->lineHeight = height;
        win->cursor.y = itemPos.y + height + itemSpacingY;
        win->cursor.x = leftX;
    }

    m_LastItemMin = itemPos;
    m_LastItemMax = itemPos + TEVector2(width, height);
    m_LastItemSize = {width, height};
    return itemPos;
}

// -------------------------------------------------------------------------
// Windows & Containers
// -------------------------------------------------------------------------
bool ForgeUIAPI::Begin(const TEString &name, bool *open, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    bool hasExplicitPos = m_HasNextWindowPos && (m_NextWindowPosCond != kForgeCond_FirstUseEver &&
                                                 m_NextWindowPosCond != kForgeCond_Appearing);
    bool hasExplicitSize = m_HasNextWindowSize && (m_NextWindowSizeCond != kForgeCond_FirstUseEver &&
                                                   m_NextWindowSizeCond != kForgeCond_Appearing);
    uint32_t dockedNodeId = FindDockedNodeForWindow(name);

    float posX = m_HasNextWindowPos ? m_NextWindowPos.x : 0.0f;
    float posY = m_HasNextWindowPos ? m_NextWindowPos.y : 0.0f;
    float width = m_HasNextWindowSize ? m_NextWindowSize.x : 400.0f;
    float height = m_HasNextWindowSize ? m_NextWindowSize.y : 300.0f;

    bool isDocked = false;
    if (dockedNodeId != 0 && m_HasDockSpace && !hasExplicitPos && !hasExplicitSize)
    {
        forge::ForgeRect r = forge::GetDockNodeRect(dockedNodeId, ctx);
        if (r.w > 1.0f && r.h > 1.0f)
        {
            float rootW = Max(1.0f, ctx->RootWidth());
            float rootH = Max(1.0f, ctx->RootHeight());
            float sx = m_LastDockSpaceSize.x / rootW;
            float sy = m_LastDockSpaceSize.y / rootH;
            posX = m_LastDockSpacePos.x + r.x * sx;
            posY = m_LastDockSpacePos.y + r.y * sy;
            width = r.w * sx;
            height = r.h * sy;
            isDocked = true;
        }
    }

    m_HasNextWindowPos = false;
    m_HasNextWindowSize = false;
    m_NextWindowPosCond = 0;
    m_NextWindowSizeCond = 0;

    bool noTitleBar = (flags & kForgeWin_NoTitleBar) != 0;
    bool noBackground = (flags & kForgeWin_NoBackground) != 0;
    bool hasMenuBar = (flags & kForgeWin_MenuBar) != 0;

    TEVector2 winPad =
        GetEffectiveStyleVarVec2(kForgeVar_WindowPadding, noTitleBar ? TEVector2(0.0f, 0.0f) : TEVector2(10.0f, 8.0f));
    float titleH = noTitleBar ? 0.0f : 26.0f;
    float winRounding = isDocked ? 0.0f : GetEffectiveStyleVarFloat(kForgeVar_WindowRounding, noTitleBar ? 0.0f : 4.0f);

    bool isClippedOut = false;
    if (isDocked)
    {
        if (const TEArray<TEString> *tabs = m_DockNodeTabs.Find(dockedNodeId))
        {
            if (tabs->Size() > 1)
            {
                TEString *activePtr = m_ActiveDockTab.Find(dockedNodeId);
                if (!activePtr || activePtr->IsEmpty())
                {
                    m_ActiveDockTab[dockedNodeId] = (*tabs)[0];
                    activePtr = m_ActiveDockTab.Find(dockedNodeId);
                }
                TEString activeKey = activePtr ? *activePtr : (*tabs)[0];
                TEString myKey = name;
                int tripleHash = name.Find("###");
                if (tripleHash >= 0)
                    myKey = name.Mid(static_cast<size_t>(tripleHash + 3));
                else
                    myKey = StripWindowIdSuffix(name);

                bool matchesActive =
                    (activeKey == name || activeKey == myKey || activeKey == StripWindowIdSuffix(name));
                isClippedOut = !matchesActive;
            }
        }
    }

    WindowLayoutState winState{};
    winState.name = name;
    winState.pos = {posX, posY};
    winState.size = {width, height};
    winState.padX = winPad.x;
    winState.padY = winPad.y;
    winState.startX = posX + winPad.x;
    winState.startY = posY + titleH + (hasMenuBar ? 24.0f : 0.0f) + winPad.y;
    winState.cursor = {winState.startX, winState.startY};
    winState.lineHeight = 0.0f;
    winState.sameLine = false;
    winState.isChild = false;
    winState.isNoTitleBar = noTitleBar;
    winState.isClippedOut = isClippedOut;
    m_WindowStack.Add(winState);

    if (isClippedOut)
    {
        ctx->GetDrawList().PushClipRect(forge::ForgeVec4(0.0f, 0.0f, 0.0f, 0.0f));
        return false;
    }

    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(posX, posY, posX + width, posY + height));

    if (!noBackground)
    {
        TEColor bg = GetEffectiveStyleColor(UIStyleCol_WindowBg, TEColor(0.118f, 0.125f, 0.141f, 1.0f));
        ctx->GetDrawList().AddRoundedRect(forge::ForgeVec2(posX, posY), forge::ForgeVec2(posX + width, posY + height),
                                          winRounding, ToRGBA(bg));
        if (isDocked)
        {
            TEColor border = GetEffectiveStyleColor(UIStyleCol_Border, TEColor(0.24f, 0.27f, 0.32f, 0.55f));
            ctx->GetDrawList().AddBorder(forge::ForgeVec2(posX, posY), forge::ForgeVec2(posX + width, posY + height),
                                         0.0f, 1.0f, ToRGBA(border));
        }
    }

    if (!noTitleBar)
    {
        TEColor titleCol = GetEffectiveStyleColor(UIStyleCol_TitleBg, TEColor(0.10f, 0.11f, 0.13f, 1.0f));
        ctx->GetDrawList().AddRoundedRect(forge::ForgeVec2(posX, posY), forge::ForgeVec2(posX + width, posY + titleH),
                                          winRounding, ToRGBA(titleCol));
        ctx->GetDrawList().AddRect(forge::ForgeVec2(posX, posY + titleH - 1.0f),
                                   forge::ForgeVec2(posX + width, posY + titleH), 0xFF332B26);

        const TEArray<TEString> *tabs = isDocked ? m_DockNodeTabs.Find(dockedNodeId) : nullptr;
        if (tabs && tabs->Size() > 1)
        {
            bool alreadyDrawn = false;
            for (const auto &entry : m_DockTabsDrawnFrame)
            {
                if (entry.Key == dockedNodeId && entry.Value == m_FrameCounter)
                {
                    alreadyDrawn = true;
                    break;
                }
            }
            if (!alreadyDrawn)
            {
                m_DockTabsDrawnFrame.Add({dockedNodeId, m_FrameCounter});
                float tabX = posX + 4.0f;
                TEVector2 mp = GetMousePos();
                auto &input = ctx->GetInput();
                TEString activeKey = m_ActiveDockTab.Find(dockedNodeId) ? m_ActiveDockTab[dockedNodeId] : (*tabs)[0];
                for (size_t i = 0; i < tabs->Size(); ++i)
                {
                    const TEString &tabId = (*tabs)[i];
                    TEString tabLabel = StripWindowIdSuffix(tabId);
                    forge::ForgeVec2 tSz = ctx->GetFont().MeasureText(tabLabel.c_str(), 13.0f);
                    float tabW = Max(68.0f, tSz.x + 20.0f);
                    bool tabHovered =
                        (mp.x >= tabX && mp.x <= tabX + tabW && mp.y >= posY + 2.0f && mp.y <= posY + titleH);
                    bool isActiveTab = (activeKey == tabId);
                    if (tabHovered && input.mousePressed[0])
                    {
                        m_ActiveDockTab[dockedNodeId] = tabId;
                        isActiveTab = true;
                    }
                    uint32_t tabBg =
                        isActiveTab
                            ? ToRGBA(GetEffectiveStyleColor(UIStyleCol_TabSelected, TEColor(0.18f, 0.21f, 0.26f, 1.0f)))
                            : (tabHovered ? ToRGBA(GetEffectiveStyleColor(UIStyleCol_TabHovered,
                                                                          TEColor(0.16f, 0.18f, 0.22f, 1.0f)))
                                          : ToRGBA(GetEffectiveStyleColor(UIStyleCol_Tab,
                                                                          TEColor(0.12f, 0.13f, 0.15f, 1.0f))));
                    ctx->GetDrawList().AddRoundedRect(forge::ForgeVec2(tabX, posY + 2.0f),
                                                      forge::ForgeVec2(tabX + tabW, posY + titleH - 1.0f), 4.0f, tabBg);
                    if (isActiveTab)
                    {
                        ctx->GetDrawList().AddRect(forge::ForgeVec2(tabX + 2.0f, posY + titleH - 3.0f),
                                                   forge::ForgeVec2(tabX + tabW - 2.0f, posY + titleH - 1.0f),
                                                   0xFFFEBE38);
                    }
                    DrawString(tabX + 10.0f, posY + 6.0f, isActiveTab ? 0xFFF8F4F0 : 0xFFAFA69E, tabLabel, 13.0f);
                    tabX += tabW + 4.0f;
                }
            }
        }
        else
        {
            TEString displayTitle = StripWindowIdSuffix(name);
            DrawString(posX + 10.0f, posY + 6.0f,
                       ToRGBA(GetEffectiveStyleColor(UIStyleCol_Text, TEColor(0.95f, 0.96f, 0.98f, 1.0f))),
                       displayTitle, 13.0f);
        }
    }

    return true;
}

void ForgeUIAPI::End()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (ctx && !m_WindowStack.IsEmpty())
        ctx->GetDrawList().PopClipRect();
    if (!m_WindowStack.IsEmpty())
        m_WindowStack.pop_back();
}

bool ForgeUIAPI::BeginChild(const TEString &strId, const TEVector2 &size, bool border, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    WindowLayoutState *parent = CurrentWindowLayout();
    float posX = parent ? parent->cursor.x : 0.0f;
    float posY = parent ? parent->cursor.y : 0.0f;
    if (parent)
        parent->sameLine = false;

    float availW = 300.0f;
    float availH = 200.0f;
    if (parent)
    {
        TEVector2 avail = GetContentRegionAvail();
        availW = avail.x;
        availH = avail.y;
    }

    float childW = (size.x > 0.0f) ? size.x : ((size.x < 0.0f) ? Max(10.0f, availW + size.x) : availW);
    float childH = (size.y > 0.0f) ? size.y : ((size.y < 0.0f) ? Max(10.0f, availH + size.y) : availH);

    WindowLayoutState childState{};
    childState.name = strId;
    childState.pos = {posX, posY};
    childState.size = {childW, childH};
    childState.padX = 0.0f;
    childState.padY = 0.0f;
    childState.startX = posX;
    childState.startY = posY;
    childState.cursor = {childState.startX, childState.startY};
    childState.isChild = true;
    childState.isNoTitleBar = true;
    childState.isClippedOut = parent ? parent->isClippedOut : false;
    m_WindowStack.Add(childState);

    if (!childState.isClippedOut)
    {
        TEColor bgCol = GetEffectiveStyleColor(UIStyleCol_ChildBg, TEColor(0.0f, 0.0f, 0.0f, 0.0f));
        if (bgCol.a > 0.0f)
        {
            float childRounding = GetEffectiveStyleVarFloat(kForgeVar_ChildRounding, 0.0f);
            ctx->GetDrawList().AddRoundedRect(forge::ForgeVec2(posX, posY),
                                              forge::ForgeVec2(posX + childW, posY + childH), childRounding,
                                              ToRGBA(bgCol));
        }
        if (border)
        {
            TEColor borderCol = GetEffectiveStyleColor(UIStyleCol_Border, TEColor(0.32f, 0.35f, 0.40f, 0.45f));
            ctx->GetDrawList().AddBorder(forge::ForgeVec2(posX, posY), forge::ForgeVec2(posX + childW, posY + childH),
                                         4.0f, 1.0f, ToRGBA(borderCol));
        }
    }

    ctx->GetDrawList().PushClipRect(childState.isClippedOut
                                        ? forge::ForgeVec4(0.0f, 0.0f, 0.0f, 0.0f)
                                        : forge::ForgeVec4(posX, posY, posX + childW, posY + childH));
    return !childState.isClippedOut;
}

void ForgeUIAPI::EndChild()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (ctx)
    {
        ctx->GetDrawList().PopClipRect();
    }
    if (!m_WindowStack.IsEmpty())
    {
        WindowLayoutState finishedChild = m_WindowStack.Back();
        m_WindowStack.pop_back();

        auto *parent = CurrentWindowLayout();
        if (parent)
        {
            m_LastItemMin = finishedChild.pos;
            m_LastItemMax = finishedChild.pos + finishedChild.size;
            m_LastItemSize = finishedChild.size;
            parent->lineHeight = finishedChild.size.y;
            parent->cursor.y = Max(parent->cursor.y, finishedChild.pos.y + finishedChild.size.y);
            parent->cursor.x =
                parent->columns.active ? parent->columns.startX[parent->columns.current] : parent->startX;
        }
    }
}

bool ForgeUIAPI::BeginMenuBar()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    auto *win = CurrentWindowLayout();
    if (!ctx || !win || win->isClippedOut)
        return false;

    const float barH = 24.0f;
    m_MenuBarSavedCursor = win->cursor;
    TEColor barBg = GetEffectiveStyleColor(UIStyleCol_MenuBarBg, TEColor(0.095f, 0.105f, 0.120f, 1.0f));
    ctx->GetDrawList().AddRect(forge::ForgeVec2(win->pos.x, win->pos.y),
                               forge::ForgeVec2(win->pos.x + win->size.x, win->pos.y + barH), ToRGBA(barBg));
    ctx->GetDrawList().AddRect(forge::ForgeVec2(win->pos.x, win->pos.y + barH - 1.0f),
                               forge::ForgeVec2(win->pos.x + win->size.x, win->pos.y + barH), 0xFF332B26);
    win->cursor = {win->pos.x + 6.0f, win->pos.y + 1.0f};
    win->lineHeight = 22.0f;
    win->sameLine = false;
    m_InMenuBar = true;
    return true;
}

void ForgeUIAPI::EndMenuBar()
{
    m_InMenuBar = false;
    if (auto *win = CurrentWindowLayout())
    {
        win->cursor = m_MenuBarSavedCursor;
        win->sameLine = false;
        win->lineHeight = 0.0f;
    }
}

bool ForgeUIAPI::BeginMenu(const TEString &label, bool enabled)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx || !m_InMenuBar)
        return false;

    TEString displayLabel = StripWindowIdSuffix(label);
    forge::ForgeVec2 ts = ctx->GetFont().MeasureText(displayLabel.c_str(), 12.5f);
    float itemW = ts.x + 16.0f;
    float itemH = 22.0f;
    auto *win = CurrentWindowLayout();
    TEVector2 pos = win ? win->cursor : TEVector2(0.0f, 0.0f);
    if (win)
    {
        win->cursor.x += itemW + 2.0f;
    }

    uint32_t id = GetID(label);
    TEVector2 mp = GetMousePos();
    bool hovered = enabled && (mp.x >= pos.x && mp.x <= pos.x + itemW && mp.y >= pos.y && mp.y <= pos.y + itemH);
    auto &input = ctx->GetInput();
    if (hovered && input.mousePressed[0])
    {
        m_OpenMenuId = (m_OpenMenuId == id) ? 0 : id;
    }
    bool isOpen = (m_OpenMenuId == id);
    if (hovered || isOpen)
    {
        uint32_t bg = isOpen ? 0xFF3E3126 : 0xFF2D2724;
        ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(itemW, itemH)), 4.0f, bg);
    }
    DrawString(pos.x + 8.0f, pos.y + 4.0f, enabled ? 0xFFF8F3F0 : 0x80808088, displayLabel, 12.5f);
    if (!isOpen)
        return false;

    WindowLayoutState menuState{};
    menuState.name = label;
    menuState.pos = {pos.x, pos.y + itemH + 1.0f};
    menuState.size = {220.0f, 260.0f};
    menuState.startX = menuState.pos.x + 4.0f;
    menuState.startY = menuState.pos.y + 4.0f;
    menuState.padX = 4.0f;
    menuState.padY = 4.0f;
    menuState.cursor = {menuState.startX, menuState.startY};
    menuState.isChild = true;
    menuState.isNoTitleBar = true;
    m_WindowStack.Add(menuState);
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(menuState.pos), ToForgeVec2(menuState.pos + menuState.size), 6.0f,
                                      0xF81B1816);
    ctx->GetDrawList().AddBorder(ToForgeVec2(menuState.pos), ToForgeVec2(menuState.pos + menuState.size), 6.0f, 1.0f,
                                 0xFF443A34);
    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(
        menuState.pos.x, menuState.pos.y, menuState.pos.x + menuState.size.x, menuState.pos.y + menuState.size.y));
    return true;
}

void ForgeUIAPI::EndMenu()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (ctx && !m_WindowStack.IsEmpty())
        ctx->GetDrawList().PopClipRect();
    if (!m_WindowStack.IsEmpty())
        m_WindowStack.pop_back();
}

bool ForgeUIAPI::MenuItem(const TEString &label, const TEString &shortcut, bool selected, bool enabled)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;
    auto *win = CurrentWindowLayout();
    float itemW = win ? Max(120.0f, win->size.x - win->padX * 2.0f) : 180.0f;
    float itemH = 22.0f;
    TEVector2 pos = AllocateItem(itemW, itemH);
    TEVector2 mp = GetMousePos();
    bool hovered = enabled && !IsCurrentWindowClippedOut() &&
                   (mp.x >= pos.x && mp.x <= pos.x + itemW && mp.y >= pos.y && mp.y <= pos.y + itemH);
    if (hovered || selected)
    {
        ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(itemW, itemH)), 4.0f,
                                          hovered ? 0xFF47372B : 0xFF332922);
    }
    TEString displayLabel = StripWindowIdSuffix(label);
    DrawString(pos.x + 8.0f, pos.y + 4.0f, enabled ? 0xFFF8F3F0 : 0x80808088, displayLabel, 12.5f);
    if (!shortcut.IsEmpty())
    {
        forge::ForgeVec2 ss = ctx->GetFont().MeasureText(shortcut.c_str(), 12.0f);
        DrawString(pos.x + itemW - ss.x - 8.0f, pos.y + 4.0f, 0xFF9EA5B2, shortcut, 12.0f);
    }
    bool clicked = hovered && ctx->GetInput().mousePressed[0];
    if (clicked)
        m_OpenMenuId = 0;
    return clicked;
}

bool ForgeUIAPI::MenuItem(const TEString &label, const TEString &shortcut, bool *p_selected, bool enabled)
{
    bool sel = p_selected ? *p_selected : false;
    bool clicked = MenuItem(label, shortcut, sel, enabled);
    if (clicked && p_selected)
        *p_selected = !(*p_selected);
    return clicked;
}

// -------------------------------------------------------------------------
// Basic Widgets
// -------------------------------------------------------------------------
bool ForgeUIAPI::Button(const TEString &label, const TEVector2 &size)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    TEVector2 avail = GetContentRegionAvail();
    float btnW =
        (size.x > 0.0f) ? size.x : ((size.x < 0.0f) ? Max(10.0f, avail.x + (size.x < -1.0f ? size.x : 0.0f)) : 100.0f);
    float btnH = (size.y > 0.0f) ? size.y : 28.0f;
    TEVector2 pos = AllocateItem(btnW, btnH);

    TEVector2 mousePos = GetMousePos();
    bool clipped = IsCurrentWindowClippedOut();
    bool hovered = !clipped && (mousePos.x >= pos.x && mousePos.x <= pos.x + btnW && mousePos.y >= pos.y &&
                                mousePos.y <= pos.y + btnH);

    auto &input = ctx->GetInput();
    bool clicked = hovered && input.mousePressed[0];

    // Determine button background color from live theme/style stack
    TEColor normalCol = GetEffectiveStyleColor(UIStyleCol_Button, TEColor(0.165f, 0.180f, 0.208f, 1.0f));
    TEColor hoverCol = GetEffectiveStyleColor(UIStyleCol_ButtonHovered, TEColor(0.24f, 0.29f, 0.37f, 1.0f));
    TEColor activeCol = GetEffectiveStyleColor(UIStyleCol_ButtonActive, TEColor(0.15f, 0.20f, 0.28f, 1.0f));
    uint32_t bgCol = ToRGBA(hovered ? (input.mouseDown[0] ? activeCol : hoverCol) : normalCol);

    float rounding = GetEffectiveStyleVarFloat(kForgeVar_FrameRounding, 4.0f);

    if ((bgCol >> 24) > 0)
    {
        ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(btnW, btnH)), rounding, bgCol);
        ctx->GetDrawList().AddBorder(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(btnW, btnH)), rounding, 1.0f,
                                     hovered ? 0xFF997766 : 0xFF54463E);
    }

    // Strip ## id suffix for rendering
    TEString displayLabel = StripWindowIdSuffix(label);

    forge::ForgeVec2 textSz = ctx->GetFont().MeasureText(displayLabel.c_str(), 14.0f);
    float textX = pos.x + Max(6.0f, (btnW - textSz.x) * 0.5f);
    float textY = pos.y + Max(4.0f, (btnH - 14.0f) * 0.5f);

    uint32_t textCol = ToRGBA(GetEffectiveStyleColor(UIStyleCol_Text, TEColor(0.95f, 0.96f, 0.98f, 1.0f)));
    DrawString(textX, textY, textCol, displayLabel);
    return clicked;
}

bool ForgeUIAPI::SmallButton(const TEString &label) { return Button(label, TEVector2(0, 20.0f)); }

bool ForgeUIAPI::InvisibleButton(const TEString &strId, const TEVector2 &size, int flags)
{
    TEVector2 pos = AllocateItem(size.x, size.y);
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx || IsCurrentWindowClippedOut())
        return false;
    TEVector2 mousePos = GetMousePos();
    bool hovered =
        (mousePos.x >= pos.x && mousePos.x <= pos.x + size.x && mousePos.y >= pos.y && mousePos.y <= pos.y + size.y);
    return hovered && ctx->GetInput().mousePressed[0];
}

void ForgeUIAPI::Text(const TEString &text)
{
    TextColored(GetEffectiveStyleColor(UIStyleCol_Text, TEColor(0.95f, 0.96f, 0.98f, 1.0f)), text);
}

void ForgeUIAPI::TextUnformatted(const TEString &text) { Text(text); }

void ForgeUIAPI::TextColored(const TEColor &color, const TEString &text)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return;

    forge::ForgeVec2 measured = ctx->GetFont().MeasureText(text.c_str(), 14.0f);
    float textW = Max(measured.x, static_cast<float>(text.Length() * 6)) + 2.0f;
    float textH = 18.0f;
    TEVector2 pos = AllocateItem(textW, textH);

    DrawString(pos.x, pos.y + 1.0f, ToRGBA(color), text);
}

void ForgeUIAPI::TextDisabled(const TEString &text)
{
    TextColored(GetEffectiveStyleColor(UIStyleCol_TextDisabled, TEColor(0.55f, 0.58f, 0.62f, 1.0f)), text);
}

void ForgeUIAPI::TextWrapped(const TEString &text) { Text(text); }

bool ForgeUIAPI::Checkbox(const TEString &label, bool *checked)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    float boxSize = 18.0f;
    float totalW = boxSize + 8.0f + static_cast<float>(label.Length() * 8);
    TEVector2 pos = AllocateItem(totalW, boxSize);

    TEVector2 mousePos = GetMousePos();
    bool hovered = !IsCurrentWindowClippedOut() && (mousePos.x >= pos.x && mousePos.x <= pos.x + totalW &&
                                                    mousePos.y >= pos.y && mousePos.y <= pos.y + boxSize);

    auto &input = ctx->GetInput();
    bool clicked = hovered && input.mousePressed[0];
    if (clicked && checked)
        *checked = !(*checked);

    // Draw checkbox box (ABGR: 0xAABBGGRR)
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(boxSize, boxSize)), 3.0f,
                                      0xFF2A221E);
    ctx->GetDrawList().AddBorder(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(boxSize, boxSize)), 3.0f, 1.0f,
                                 hovered ? 0xFFFF9050 : 0xFF554840);

    if (checked && *checked)
    {
        ctx->GetDrawList().AddRect(ToForgeVec2(pos + TEVector2(4.0f, 4.0f)),
                                   ToForgeVec2(pos + TEVector2(boxSize - 4.0f, boxSize - 4.0f)), 0xFFFF9050);
    }

    DrawString(pos.x + boxSize + 6.0f, pos.y + 2.0f, 0xFFFFFFFF, label);
    return clicked;
}

bool ForgeUIAPI::RadioButton(const TEString &label, bool active)
{
    bool val = active;
    return Checkbox(label, &val);
}

bool ForgeUIAPI::RadioButton(const TEString &label, int *v, int v_button)
{
    if (!v)
        return false;
    bool active = (*v == v_button);
    if (Checkbox(label, &active) && active)
    {
        *v = v_button;
        return true;
    }
    return false;
}

// -------------------------------------------------------------------------
// Sliders & Drags
// -------------------------------------------------------------------------
bool ForgeUIAPI::SliderFloat(const TEString &label, float *v, float v_min, float v_max, const TEString &format,
                             int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return forge::SliderFloat(std::string_view(label.c_str(), label.Length()), v, v_min, v_max,
                              forge::ForgeDimension::Px(200.0f), {}, ctx);
}

bool ForgeUIAPI::SliderInt(const TEString &label, int *v, int v_min, int v_max, const TEString &format, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return forge::SliderInt(std::string_view(label.c_str(), label.Length()), reinterpret_cast<int32_t *>(v), v_min,
                            v_max, forge::ForgeDimension::Px(200.0f), {}, ctx);
}

bool ForgeUIAPI::DragFloat(const TEString &label, float *value, float speed, float min, float max,
                           const TEString &format, int flags)
{
    return forge::DragFloat(std::string_view(label.c_str(), label.Length()), value, speed, min, max,
                            format.IsEmpty() ? "%.2f" : format.c_str(), static_cast<forge::ForgeContext *>(m_Context));
}

bool ForgeUIAPI::DragFloat2(const TEString &label, float *v, float speed, float min, float max, const TEString &format,
                            int flags)
{
    return forge::DragFloat2(std::string_view(label.c_str(), label.Length()), v, speed, min, max,
                             format.IsEmpty() ? "%.2f" : format.c_str(), static_cast<forge::ForgeContext *>(m_Context));
}

bool ForgeUIAPI::DragFloat3(const TEString &label, float *v, float speed, float min, float max, const TEString &format,
                            int flags)
{
    return forge::DragFloat3(std::string_view(label.c_str(), label.Length()), v, speed, min, max,
                             format.IsEmpty() ? "%.2f" : format.c_str(), static_cast<forge::ForgeContext *>(m_Context));
}

bool ForgeUIAPI::DragFloat4(const TEString &label, float *v, float speed, float min, float max, const TEString &format,
                            int flags)
{
    return forge::DragFloat4(std::string_view(label.c_str(), label.Length()), v, speed, min, max,
                             format.IsEmpty() ? "%.2f" : format.c_str(), static_cast<forge::ForgeContext *>(m_Context));
}

bool ForgeUIAPI::DragInt(const TEString &label, int *v, float speed, int min, int max)
{
    return forge::DragInt(std::string_view(label.c_str(), label.Length()), reinterpret_cast<int32_t *>(v), speed, min,
                          max, static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Input Fields
// -------------------------------------------------------------------------
bool ForgeUIAPI::InputText(const TEString &label, TEString &value, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    TEVector2 avail = GetContentRegionAvail();
    float requestedW = CalcItemWidth();
    m_HasNextItemWidth = false;
    float boxW = Min(requestedW > 0.0f ? requestedW : 220.0f, Max(40.0f, avail.x));
    float boxH = 28.0f;
    TEVector2 pos = AllocateItem(boxW, boxH);

    bool clipped = IsCurrentWindowClippedOut();
    TEVector2 mousePos = GetMousePos();
    bool hovered = !clipped && (mousePos.x >= pos.x && mousePos.x <= pos.x + boxW && mousePos.y >= pos.y &&
                                mousePos.y <= pos.y + boxH);

    auto &input = ctx->GetInput();
    uint32_t itemId = GetID(label);
    if (!clipped && input.mousePressed[0])
    {
        if (hovered)
            m_FocusedInputId = itemId;
        else if (m_FocusedInputId == itemId)
            m_FocusedInputId = 0;
    }

    bool focused = !clipped && (m_FocusedInputId == itemId);
    bool changed = false;
    if (focused)
    {
        if (input.keyEscape || input.keyEnter)
        {
            m_FocusedInputId = 0;
            focused = false;
        }
        else
        {
            if (input.keyBackspace && !value.IsEmpty())
            {
                value = value.Left(value.Length() - 1);
                changed = true;
            }
            if (input.textInputLength > 0)
            {
                value += TEString(input.textInputBuffer);
                changed = true;
            }
        }
    }

    // Draw input box background & border
    uint32_t borderCol = focused ? 0xFFFEBE38 : (hovered ? 0xFFDF8040 : 0xFF453A35);
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(boxW, boxH)), 4.0f, 0xFF201C1A);
    ctx->GetDrawList().AddBorder(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(boxW, boxH)), 4.0f, 1.0f, borderCol);

    // Draw value string & caret clipped inside box bounds
    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(pos.x + 2.0f, pos.y, pos.x + boxW - 2.0f, pos.y + boxH));
    DrawString(pos.x + 8.0f, pos.y + 7.0f, 0xFFFFFFFF, value);

    // Draw blinking caret when focused
    if (focused && ((m_FrameCounter / 30) % 2 == 0))
    {
        forge::ForgeVec2 sz = ctx->GetFont().MeasureText(value.c_str(), 14.0f);
        float caretX = pos.x + 8.0f + sz.x + 1.0f;
        ctx->GetDrawList().AddRect(forge::ForgeVec2(caretX, pos.y + 5.0f),
                                   forge::ForgeVec2(caretX + 1.5f, pos.y + boxH - 5.0f), 0xFFFEBE38);
    }
    ctx->GetDrawList().PopClipRect();

    // Draw label outside box (strip ## id)
    TEString displayLabel = label;
    int hashIdx = displayLabel.Find("##");
    if (hashIdx >= 0)
        displayLabel = displayLabel.Left(static_cast<size_t>(hashIdx));

    if (!displayLabel.IsEmpty())
    {
        DrawString(pos.x + boxW + 8.0f, pos.y + 7.0f, 0xFFCCCCCC, displayLabel);
    }

    return changed;
}

bool ForgeUIAPI::InputText(const TEString &label, char *buf, size_t bufSize, int flags)
{
    if (!buf)
        return false;
    TEString strVal(buf);
    bool changed = InputText(label, strVal, flags);
    if (changed)
    {
        size_t len = Min(strVal.Length(), bufSize - 1);
        std::memcpy(buf, strVal.c_str(), len);
        buf[len] = '\0';
    }
    return changed;
}

bool ForgeUIAPI::InputTextWithHint(const TEString &label, const TEString &hint, TEString &value, int flags)
{
    bool changed = InputText(label, value, flags);
    if (value.IsEmpty() && !hint.IsEmpty())
    {
        DrawString(m_LastItemMin.x + 8.0f, m_LastItemMin.y + 7.0f, 0xFF7D8596, hint);
    }
    return changed;
}

bool ForgeUIAPI::InputTextWithHint(const TEString &label, const char *hint, char *buf, size_t bufSize, int flags)
{
    return InputText(label, buf, bufSize, flags);
}

bool ForgeUIAPI::InputTextMultiline(const TEString &label, TEString &value, const TEVector2 &size, int flags)
{
    return InputText(label, value, flags);
}

bool ForgeUIAPI::InputTextMultiline(const TEString &label, char *buf, size_t bufSize, const TEVector2 &size, int flags)
{
    return forge::InputTextMultiline(std::string_view(label.c_str(), label.Length()), buf, bufSize, ToForgeVec2(size),
                                     static_cast<forge::ForgeContext *>(m_Context));
}

bool ForgeUIAPI::InputInt(const TEString &label, int *v, int step, int step_fast, int flags)
{
    return forge::InputInt(std::string_view(label.c_str(), label.Length()), reinterpret_cast<int32_t *>(v), step,
                           step_fast, static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Color Pickers & Edits
// -------------------------------------------------------------------------
bool ForgeUIAPI::ColorEdit3(const TEString &label, float *col)
{
    if (!col)
        return false;
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    forge::ForgeColor fc(col[0], col[1], col[2], 1.0f);
    bool changed = forge::ColorPicker(std::string_view(label.c_str(), label.Length()), &fc,
                                      forge::ForgeDimension::Px(200.0f), ctx);
    if (changed)
    {
        col[0] = fc.r;
        col[1] = fc.g;
        col[2] = fc.b;
    }
    return changed;
}

bool ForgeUIAPI::ColorEdit4(const TEString &label, float *col, int flags) { return ColorEdit3(label, col); }

bool ForgeUIAPI::ColorPicker4(const TEString &label, float *col, int flags) { return ColorEdit3(label, col); }

bool ForgeUIAPI::ColorButton(const TEString &desc_id, const TEVector4 &col, int flags, const TEVector2 &size)
{
    return forge::ColorButton(std::string_view(desc_id.c_str(), desc_id.Length()),
                              forge::ForgeColor(col.x, col.y, col.z, col.w), ToForgeVec2(size),
                              static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Combos & Selectables
// -------------------------------------------------------------------------
bool ForgeUIAPI::Combo(const TEString &label, int *currentItem, const char *const items[], int itemsCount,
                       int popupMaxHeightInItems)
{
    static bool s_DropdownOpen = false;
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return forge::Dropdown(std::string_view(label.c_str(), label.Length()), reinterpret_cast<int32_t *>(currentItem),
                           items, static_cast<size_t>(itemsCount), &s_DropdownOpen, forge::ForgeDimension::Px(200.0f),
                           ctx);
}

bool ForgeUIAPI::BeginCombo(const TEString &label, const TEString &previewValue, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    TEVector2 avail = GetContentRegionAvail();
    float requestedW = CalcItemWidth();
    m_HasNextItemWidth = false;
    float comboW = Min(requestedW > 0.0f ? requestedW : 200.0f, Max(60.0f, avail.x));
    float comboH = 26.0f;
    TEVector2 pos = AllocateItem(comboW, comboH);

    bool clipped = IsCurrentWindowClippedOut();
    TEVector2 mp = GetMousePos();
    bool hovered = !clipped && (mp.x >= pos.x && mp.x <= pos.x + comboW && mp.y >= pos.y && mp.y <= pos.y + comboH);

    uint32_t id = GetID(label);
    if (!clipped && hovered && ctx->GetInput().mousePressed[0])
    {
        m_OpenComboId = (m_OpenComboId == id) ? 0 : id;
    }
    bool isOpen = !clipped && (m_OpenComboId == id);

    TEColor bgCol = GetEffectiveStyleColor(hovered ? UIStyleCol_FrameBgHovered : UIStyleCol_FrameBg,
                                           TEColor(0.118f, 0.129f, 0.153f, 1.0f));
    float rounding = GetEffectiveStyleVarFloat(kForgeVar_FrameRounding, 4.0f);
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(comboW, comboH)), rounding,
                                      ToRGBA(bgCol));
    ctx->GetDrawList().AddBorder(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(comboW, comboH)), rounding, 1.0f,
                                 isOpen ? 0xFFFEBE38 : (hovered ? 0xFF997766 : 0xFF453A35));

    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(pos.x + 2.0f, pos.y, pos.x + comboW - 22.0f, pos.y + comboH));
    DrawString(pos.x + 8.0f, pos.y + 6.0f,
               ToRGBA(GetEffectiveStyleColor(UIStyleCol_Text, TEColor(0.95f, 0.96f, 0.98f, 1.0f))), previewValue,
               12.5f);
    ctx->GetDrawList().PopClipRect();

    // Small downward chevron indicator
    DrawString(pos.x + comboW - 15.0f, pos.y + 6.0f, 0xFFB5ACA4, "v", 11.5f);

    if (!isOpen)
        return false;

    WindowLayoutState popupState{};
    popupState.name = label + "##ComboPopup";
    popupState.pos = {pos.x, pos.y + comboH + 2.0f};
    popupState.size = {comboW, 180.0f};
    popupState.startX = popupState.pos.x + 4.0f;
    popupState.startY = popupState.pos.y + 4.0f;
    popupState.padX = 4.0f;
    popupState.padY = 4.0f;
    popupState.cursor = {popupState.startX, popupState.startY};
    popupState.isChild = true;
    popupState.isNoTitleBar = true;
    m_WindowStack.Add(popupState);
    m_InComboPopup = true;
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(popupState.pos), ToForgeVec2(popupState.pos + popupState.size), 6.0f,
                                      0xF81B1816);
    ctx->GetDrawList().AddBorder(ToForgeVec2(popupState.pos), ToForgeVec2(popupState.pos + popupState.size), 6.0f, 1.0f,
                                 0xFF443A34);
    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(popupState.pos.x, popupState.pos.y,
                                                     popupState.pos.x + popupState.size.x,
                                                     popupState.pos.y + popupState.size.y));
    return true;
}

void ForgeUIAPI::EndCombo()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (m_InComboPopup)
    {
        if (ctx && !m_WindowStack.IsEmpty())
            ctx->GetDrawList().PopClipRect();
        if (!m_WindowStack.IsEmpty())
            m_WindowStack.pop_back();
        m_InComboPopup = false;
    }
}

bool ForgeUIAPI::Selectable(const TEString &label, bool selected, int flags, const TEVector2 &size)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    TEVector2 avail = GetContentRegionAvail();
    float itemW = (size.x > 0.0f) ? size.x : Max(20.0f, avail.x);
    float itemH = (size.y > 0.0f) ? size.y : 22.0f;
    TEVector2 pos = AllocateItem(itemW, itemH);

    bool clipped = IsCurrentWindowClippedOut();
    TEVector2 mp = GetMousePos();
    bool hovered = !clipped && (mp.x >= pos.x && mp.x <= pos.x + itemW && mp.y >= pos.y && mp.y <= pos.y + itemH);
    if (hovered || selected)
    {
        ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(itemW, itemH)), 4.0f,
                                          hovered ? 0xFF47372B : 0xFF332922);
    }
    TEString displayLabel = StripWindowIdSuffix(label);
    DrawString(pos.x + 8.0f, pos.y + 4.0f, 0xFFF8F3F0, displayLabel, 12.5f);
    bool clicked = hovered && ctx->GetInput().mousePressed[0];
    if (clicked && m_InComboPopup)
        m_OpenComboId = 0;
    return clicked;
}

bool ForgeUIAPI::Selectable(const TEString &label, bool *selected, int flags, const TEVector2 &size)
{
    return forge::Selectable(std::string_view(label.c_str(), label.Length()), selected, ToForgeVec2(size),
                             static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Images
// -------------------------------------------------------------------------
void ForgeUIAPI::Image(void *userTextureId, const TEVector2 &size, const TEVector2 &uv0, const TEVector2 &uv1,
                       const TEVector4 &tintCol)
{
    TEVector2 pos = AllocateItem(size.x, size.y);
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
    {
        uint64_t handle = reinterpret_cast<uintptr_t>(userTextureId);
        ctx->GetDrawList().AddTexturedQuad(ToForgeVec2(pos), ToForgeVec2(pos + size), ToForgeVec2(uv0),
                                           ToForgeVec2(uv1), handle);
    }
}

bool ForgeUIAPI::ImageButton(const TEString &strId, void *userTextureId, const TEVector2 &size, const TEVector2 &uv0,
                             const TEVector2 &uv1)
{
    uint64_t handle = reinterpret_cast<uintptr_t>(userTextureId);
    return forge::ImageButton(std::string_view(strId.c_str(), strId.Length()), handle, ToForgeVec2(size),
                              ToForgeVec2(uv0), ToForgeVec2(uv1), static_cast<forge::ForgeContext *>(m_Context));
}

void ForgeUIAPI::InvalidateTexture(void *userTextureId) {}

// -------------------------------------------------------------------------
// Layout, Groups, Spacing
// -------------------------------------------------------------------------
void ForgeUIAPI::Separator()
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        float leftX = win->columns.active ? win->columns.startX[win->columns.current] : win->startX;
        if (win->sameLine || win->cursor.x > leftX + 0.5f)
            NewLine();
        float sepW = Max(10.0f, win->size.x - (leftX - win->pos.x) - Max(win->padX, 8.0f));
        TEVector2 pos = AllocateItem(sepW, 2.0f);
        if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        {
            uint32_t sepCol = ToRGBA(GetEffectiveStyleColor(UIStyleCol_Separator, TEColor(0.32f, 0.35f, 0.40f, 0.45f)));
            ctx->GetDrawList().AddRect(ToForgeVec2(pos), ToForgeVec2(pos + TEVector2(sepW, 1.0f)), sepCol);
        }
    }
}

void ForgeUIAPI::SeparatorEx(int flags) { Separator(); }

void ForgeUIAPI::Spacing()
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        float leftX = win->columns.active ? win->columns.startX[win->columns.current] : win->startX;
        if (win->sameLine || win->cursor.x > leftX + 0.5f)
            NewLine();
        win->cursor.y += 8.0f;
    }
}

void ForgeUIAPI::NewLine()
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        win->cursor.y += (win->lineHeight > 0.0f ? win->lineHeight : 18.0f) + 6.0f;
        win->cursor.x = win->columns.active ? win->columns.startX[win->columns.current] : win->startX;
        win->lineHeight = 0.0f;
        win->sameLine = false;
    }
}

void ForgeUIAPI::SameLine(float offset_from_start_x, float spacing)
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        float itemSpacing = (spacing >= 0.0f) ? spacing : 8.0f;
        win->sameLine = true;
        win->sameLineSpacing = itemSpacing;
        if (m_LastItemMax.x > m_LastItemMin.x || m_LastItemMax.y > m_LastItemMin.y)
        {
            win->cursor.y = m_LastItemMin.y;
            win->lineHeight = Max(win->lineHeight, m_LastItemMax.y - m_LastItemMin.y);
            win->cursor.x =
                (offset_from_start_x > 0.0f) ? (win->startX + offset_from_start_x) : (m_LastItemMax.x + itemSpacing);
        }
        else if (offset_from_start_x > 0.0f)
        {
            win->cursor.x = win->startX + offset_from_start_x;
        }
    }
}

void ForgeUIAPI::Dummy(const TEVector2 &size) { AllocateItem(size.x, size.y); }

void ForgeUIAPI::BeginGroup() {}
void ForgeUIAPI::EndGroup() {}
void ForgeUIAPI::Indent(float indentW)
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        win->startX += (indentW > 0.0f ? indentW : 20.0f);
        win->cursor.x = win->startX;
    }
}

void ForgeUIAPI::Unindent(float indentW)
{
    auto *win = CurrentWindowLayout();
    if (win)
    {
        win->startX = Max(0.0f, win->startX - (indentW > 0.0f ? indentW : 20.0f));
        win->cursor.x = win->startX;
    }
}

void ForgeUIAPI::Columns(int count, const char *id, bool border)
{
    auto *win = CurrentWindowLayout();
    if (!win)
        return;
    if (count <= 1)
    {
        win->columns.active = false;
        return;
    }
    win->columns.active = true;
    win->columns.count = Min(count, 16);
    win->columns.current = 0;
    win->columns.columnStartY = win->cursor.y;
    win->columns.maxCursorY = win->cursor.y;
    float availW = win->size.x - (win->startX - win->pos.x) - 12.0f;
    float colW = availW / static_cast<float>(win->columns.count);
    float curX = win->startX;
    for (int i = 0; i < win->columns.count; ++i)
    {
        win->columns.widths[i] = colW;
        win->columns.startX[i] = curX;
        curX += colW;
    }
    win->cursor.x = win->columns.startX[0];
}

void ForgeUIAPI::NextColumn()
{
    auto *win = CurrentWindowLayout();
    if (!win || !win->columns.active)
        return;
    win->columns.maxCursorY = Max(win->columns.maxCursorY, win->cursor.y);
    win->columns.current++;
    if (win->columns.current >= win->columns.count)
    {
        win->columns.current = 0;
        win->columns.columnStartY = win->columns.maxCursorY;
        win->cursor.y = win->columns.columnStartY;
    }
    else
    {
        win->cursor.y = win->columns.columnStartY;
    }
    win->cursor.x = win->columns.startX[win->columns.current];
    win->lineHeight = 0.0f;
    win->sameLine = false;
}

void ForgeUIAPI::SetColumnWidth(int columnIndex, float width)
{
    auto *win = CurrentWindowLayout();
    if (!win || !win->columns.active || columnIndex < 0 || columnIndex >= win->columns.count)
        return;
    win->columns.widths[columnIndex] = width;
    float curX = win->columns.startX[0];
    for (int i = 0; i < win->columns.count; ++i)
    {
        win->columns.startX[i] = curX;
        curX += win->columns.widths[i];
    }
    win->cursor.x = win->columns.startX[win->columns.current];
}

void ForgeUIAPI::AlignTextToFramePadding() {}

// -------------------------------------------------------------------------
// ID & Item Stack
// -------------------------------------------------------------------------
void ForgeUIAPI::PushID(const TEString &strId)
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        ctx->PushID(std::string_view(strId.c_str(), strId.Length()));
}

void ForgeUIAPI::PushID(int intId)
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        ctx->PushID(intId);
}

void ForgeUIAPI::PopID()
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        ctx->PopID();
}

unsigned int ForgeUIAPI::GetID(const TEString &strId)
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
        return static_cast<unsigned int>(ctx->GetID(std::string_view(strId.c_str(), strId.Length())));
    return 0;
}

void ForgeUIAPI::PushItemWidth(float itemWidth) { m_ItemWidthStack.Add(itemWidth); }
void ForgeUIAPI::PopItemWidth()
{
    if (!m_ItemWidthStack.IsEmpty())
        m_ItemWidthStack.pop_back();
}
void ForgeUIAPI::PushMultiItemsWidths(int components, float width_full)
{
    if (components > 0)
        m_ItemWidthStack.Add(width_full / static_cast<float>(components));
}
float ForgeUIAPI::CalcItemWidth()
{
    if (m_HasNextItemWidth && m_NextItemWidth > 0.0f)
        return m_NextItemWidth;
    if (!m_ItemWidthStack.IsEmpty() && m_ItemWidthStack.Back() > 0.0f)
        return m_ItemWidthStack.Back();
    return 220.0f;
}
void ForgeUIAPI::BeginDisabled(bool disabled) {}
void ForgeUIAPI::EndDisabled() {}

// -------------------------------------------------------------------------
// Styling & Fonts
// -------------------------------------------------------------------------
void ForgeUIAPI::PushStyleColor(int idx, const TEColor &color) { m_StyleColorStack.Add({idx, color}); }

void ForgeUIAPI::PopStyleColor(int count)
{
    for (int i = 0; i < count && !m_StyleColorStack.IsEmpty(); ++i)
        m_StyleColorStack.pop_back();
}

void ForgeUIAPI::PushStyleVar(int idx, float val)
{
    m_StyleVarFloatStack.Add({idx, val});
    m_StyleVarKindStack.Add(0);
}

void ForgeUIAPI::PushStyleVar(int idx, const TEVector2 &val)
{
    m_StyleVarVec2Stack.Add({idx, val});
    m_StyleVarKindStack.Add(1);
}

void ForgeUIAPI::PopStyleVar(int count)
{
    for (int i = 0; i < count && !m_StyleVarKindStack.IsEmpty(); ++i)
    {
        int kind = m_StyleVarKindStack.Back();
        m_StyleVarKindStack.pop_back();
        if (kind == 0 && !m_StyleVarFloatStack.IsEmpty())
            m_StyleVarFloatStack.pop_back();
        else if (kind == 1 && !m_StyleVarVec2Stack.IsEmpty())
            m_StyleVarVec2Stack.pop_back();
    }
}

void ForgeUIAPI::PushFont(void *font) {}
void ForgeUIAPI::PopFont() {}
void *ForgeUIAPI::GetDefaultFont() { return nullptr; }
void *ForgeUIAPI::GetFontAtlasTextureID() { return nullptr; }

// -------------------------------------------------------------------------
// Tables
// -------------------------------------------------------------------------
bool ForgeUIAPI::BeginTable(const TEString &strId, int column, int flags, const TEVector2 &outerSize, float innerWidth)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return forge::BeginTable(std::string_view(strId.c_str(), strId.Length()), column, outerSize.x, ctx);
}
void ForgeUIAPI::EndTable() { forge::EndTable(static_cast<forge::ForgeContext *>(m_Context)); }
void ForgeUIAPI::TableSetupColumn(const TEString &label, int flags, float initWidthOrWeight, unsigned int userId)
{
    forge::TableSetupColumn(std::string_view(label.c_str(), label.Length()), initWidthOrWeight,
                            static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::TableHeadersRow() { forge::TableHeadersRow(static_cast<forge::ForgeContext *>(m_Context)); }
bool ForgeUIAPI::TableNextColumn() { return forge::TableNextColumn(static_cast<forge::ForgeContext *>(m_Context)); }
void ForgeUIAPI::TableNextRow(float rowMinHeight, int rowFlags)
{
    forge::TableNextRow(rowMinHeight > 0.0f ? rowMinHeight : 24.0f, static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Trees & Collapsing Headers
// -------------------------------------------------------------------------
bool ForgeUIAPI::TreeNodeEx(const TEString &label, int flags)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    bool defaultOpen = (flags & (1 << 5)) != 0; // ImGuiTreeNodeFlags_DefaultOpen
    bool isLeaf = (flags & (1 << 8)) != 0;      // ImGuiTreeNodeFlags_Leaf
    return forge::TreeNodeEx(std::string_view(label.c_str(), label.Length()), defaultOpen, isLeaf, ctx);
}
bool ForgeUIAPI::TreeNodeEx(void *ptrId, int flags, const TEString &text) { return TreeNodeEx(text, flags); }
void ForgeUIAPI::TreePop() { forge::TreePop(static_cast<forge::ForgeContext *>(m_Context)); }

bool ForgeUIAPI::CollapsingHeader(const TEString &label, int flags)
{
    static bool s_Expanded = true;
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return forge::CollapsingHeader(std::string_view(label.c_str(), label.Length()), &s_Expanded, ctx);
}

void ForgeUIAPI::SetNextItemOpen(bool isOpen)
{
    forge::SetNextItemOpen(isOpen, static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Popups, Tooltips, Focus & Cursor
// -------------------------------------------------------------------------
void ForgeUIAPI::OpenPopup(const TEString &strId)
{
    forge::OpenPopup(std::string_view(strId.c_str(), strId.Length()), static_cast<forge::ForgeContext *>(m_Context));
}
bool ForgeUIAPI::BeginPopup(const TEString &strId, int flags)
{
    m_HasNextWindowPos = false;
    m_HasNextWindowSize = false;
    m_NextWindowPosCond = 0;
    m_NextWindowSizeCond = 0;
    return forge::BeginPopup(std::string_view(strId.c_str(), strId.Length()),
                             static_cast<forge::ForgeContext *>(m_Context));
}
bool ForgeUIAPI::BeginPopupContextWindow(const TEString &strId, int mouseButton, bool alsoOverItems)
{
    m_HasNextWindowPos = false;
    m_HasNextWindowSize = false;
    m_NextWindowPosCond = 0;
    m_NextWindowSizeCond = 0;
    return forge::BeginPopupContextWindow(std::string_view(strId.c_str(), strId.Length()), mouseButton,
                                          static_cast<forge::ForgeContext *>(m_Context));
}
bool ForgeUIAPI::BeginPopupContextItem(const TEString &strId, int mouseButton)
{
    m_HasNextWindowPos = false;
    m_HasNextWindowSize = false;
    m_NextWindowPosCond = 0;
    m_NextWindowSizeCond = 0;
    return forge::BeginPopupContextItem(std::string_view(strId.c_str(), strId.Length()), mouseButton,
                                        static_cast<forge::ForgeContext *>(m_Context));
}
bool ForgeUIAPI::BeginPopupModal(const TEString &name, bool *open, int flags)
{
    m_HasNextWindowPos = false;
    m_HasNextWindowSize = false;
    m_NextWindowPosCond = 0;
    m_NextWindowSizeCond = 0;
    return forge::ModalDialog(std::string_view(name.c_str(), name.Length()), open, forge::ForgeDimension::Px(400.0f),
                              forge::ForgeDimension::Px(250.0f), static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::EndPopup() { forge::EndPopup(static_cast<forge::ForgeContext *>(m_Context)); }
void ForgeUIAPI::CloseCurrentPopup() { forge::CloseCurrentPopup(static_cast<forge::ForgeContext *>(m_Context)); }
bool ForgeUIAPI::IsPopupOpen(const TEString &strId)
{
    return forge::IsPopupOpen(std::string_view(strId.c_str(), strId.Length()),
                              static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::BeginTooltip() { forge::BeginTooltip(static_cast<forge::ForgeContext *>(m_Context)); }
void ForgeUIAPI::EndTooltip() { forge::EndTooltip(static_cast<forge::ForgeContext *>(m_Context)); }
void ForgeUIAPI::SetTooltip(const TEString &text)
{
    forge::SetTooltip(std::string_view(text.c_str(), text.Length()), static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::SetItemTooltip(const TEString &text) { SetTooltip(text); }
void ForgeUIAPI::SetItemDefaultFocus() {}
void ForgeUIAPI::SetMouseCursor(int cursorType) {}

// -------------------------------------------------------------------------
// Drag & Drop
// -------------------------------------------------------------------------
bool ForgeUIAPI::BeginDragDropSource(int flags)
{
    return forge::BeginDragDropSource(static_cast<forge::ForgeContext *>(m_Context));
}
bool ForgeUIAPI::SetDragDropPayload(const TEString &type, const void *data, size_t size, int cond)
{
    return forge::SetDragDropPayload(std::string_view(type.c_str(), type.Length()), data, size,
                                     static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::EndDragDropSource() { forge::EndDragDropSource(static_cast<forge::ForgeContext *>(m_Context)); }
bool ForgeUIAPI::BeginDragDropTarget()
{
    return forge::BeginDragDropTarget(static_cast<forge::ForgeContext *>(m_Context));
}
const TimeGUIPayload *ForgeUIAPI::AcceptDragDropPayload(const TEString &type, int flags)
{
    const auto *p = forge::AcceptDragDropPayload(std::string_view(type.c_str(), type.Length()),
                                                 static_cast<forge::ForgeContext *>(m_Context));
    return reinterpret_cast<const TimeGUIPayload *>(p);
}
void ForgeUIAPI::EndDragDropTarget() { forge::EndDragDropTarget(static_cast<forge::ForgeContext *>(m_Context)); }
const TimeGUIPayload *ForgeUIAPI::GetDragDropPayload()
{
    return reinterpret_cast<const TimeGUIPayload *>(
        forge::GetDragDropPayload(static_cast<forge::ForgeContext *>(m_Context)));
}

// -------------------------------------------------------------------------
// Docking
// -------------------------------------------------------------------------
unsigned int ForgeUIAPI::DockSpace(unsigned int id, const TEVector2 &size, int flags)
{
    if (auto *win = CurrentWindowLayout())
    {
        float availW = (size.x > 0.0f) ? size.x : Max(1.0f, (win->pos.x + win->size.x) - win->cursor.x);
        float availH = (size.y > 0.0f) ? size.y : Max(1.0f, (win->pos.y + win->size.y) - win->cursor.y);
        m_LastDockSpaceId = id;
        m_LastDockSpacePos = win->cursor;
        m_LastDockSpaceSize = {availW, availH};
        m_HasDockSpace = true;
    }
    unsigned int res = forge::DockSpace(id, ToForgeVec2(size), static_cast<forge::ForgeContext *>(m_Context));

    // When a project already carries an ImGui Layout.ini, BuildDefaultTopology() is skipped by EditorLayoutManager.
    // Populate ForgeUI's default editor dock layout so panels never stack un-docked at (0,0).
    if (m_DockedWindowToNode.IsEmpty() && id != 0)
    {
        DockBuilderRemoveNode(id);
        DockBuilderAddNode(id, 0);
        auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
        float rw = ctx ? ctx->RootWidth() : static_cast<float>(m_Width);
        float rh = ctx ? ctx->RootHeight() : static_cast<float>(m_Height);
        DockBuilderSetNodeSize(id, TEVector2(rw, rh));

        unsigned int mainId = id;
        unsigned int rightId = DockBuilderSplitNode(mainId, 1, 0.25f, nullptr, &mainId);
        unsigned int bottomId = DockBuilderSplitNode(mainId, 3, 0.28f, nullptr, &mainId);
        unsigned int rightBottomId = DockBuilderSplitNode(rightId, 3, 0.55f, nullptr, &rightId);

        DockBuilderDockWindow("Viewport", mainId);
        DockBuilderDockWindow("Scene Hierarchy", rightId);
        DockBuilderDockWindow("Properties", rightBottomId);
        DockBuilderDockWindow("Content Browser", bottomId);
        DockBuilderDockWindow("Action History", bottomId);
        DockBuilderDockWindow("Console & Terminal", bottomId);
        DockBuilderFinish(id);
    }

    return res;
}
void ForgeUIAPI::DockBuilderRemoveNode(unsigned int nodeId)
{
    m_DockedWindowToNode.Clear();
    m_DockNodeTabs.Clear();
    m_ActiveDockTab.Clear();
    forge::DockBuilderRemoveNode(nodeId, static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::DockBuilderAddNode(unsigned int nodeId, int flags)
{
    forge::DockBuilderAddNode(nodeId, static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::DockBuilderSetNodeSize(unsigned int nodeId, const TEVector2 &size)
{
    forge::DockBuilderSetNodeSize(nodeId, ToForgeVec2(size), static_cast<forge::ForgeContext *>(m_Context));
}
unsigned int ForgeUIAPI::DockBuilderSplitNode(unsigned int nodeId, int splitDir, float sizeRatio,
                                              unsigned int *outIdDir1, unsigned int *outIdDir2)
{
    forge::ForgeSplitDir dir = forge::ForgeSplitDir::None;
    switch (splitDir)
    {
    case 0:
        dir = forge::ForgeSplitDir::Left;
        break;
    case 1:
        dir = forge::ForgeSplitDir::Right;
        break;
    case 2:
        dir = forge::ForgeSplitDir::Up;
        break;
    case 3:
        dir = forge::ForgeSplitDir::Down;
        break;
    default:
        break;
    }
    unsigned int idA = 0;
    unsigned int idB = 0;
    forge::DockBuilderSplitNode(nodeId, dir, sizeRatio, &idA, &idB, static_cast<forge::ForgeContext *>(m_Context));
    // RecomputeDockBounds assigns Right/Down split slice to childB and remainder to childA
    bool dirIsChildB = (dir == forge::ForgeSplitDir::Right || dir == forge::ForgeSplitDir::Down);
    unsigned int dirNode = dirIsChildB ? idB : idA;
    unsigned int oppNode = dirIsChildB ? idA : idB;
    if (outIdDir1)
        *outIdDir1 = dirNode;
    if (outIdDir2)
        *outIdDir2 = oppNode;
    return dirNode;
}
void ForgeUIAPI::DockBuilderDockWindow(const TEString &windowName, unsigned int nodeId)
{
    m_DockedWindowToNode[windowName] = nodeId;
    TEArray<TEString> &tabs = m_DockNodeTabs[nodeId];
    if (!tabs.Contains(windowName))
        tabs.Add(windowName);
    if (!m_ActiveDockTab.Find(nodeId))
        m_ActiveDockTab[nodeId] = tabs[0];
    forge::DockBuilderDockWindow(std::string_view(windowName.c_str(), windowName.Length()), nodeId,
                                 static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::DockBuilderFinish(unsigned int nodeId)
{
    forge::DockBuilderFinish(nodeId, static_cast<forge::ForgeContext *>(m_Context));
}

// -------------------------------------------------------------------------
// Tabs & Cards
// -------------------------------------------------------------------------
bool ForgeUIAPI::BeginTabItem(const TEString &label, bool *open, int flags)
{
    return forge::BeginTabItem(std::string_view(label.c_str(), label.Length()), open,
                               static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::EndTabItem() { forge::EndTabItem(static_cast<forge::ForgeContext *>(m_Context)); }
bool ForgeUIAPI::BeginTabBar(const TEString &strId, int flags)
{
    return forge::BeginTabBar(std::string_view(strId.c_str(), strId.Length()),
                              static_cast<forge::ForgeContext *>(m_Context));
}
void ForgeUIAPI::EndTabBar() { forge::EndTabBar(static_cast<forge::ForgeContext *>(m_Context)); }
bool ForgeUIAPI::BeginProjectCard(const TEString &id, const TEVector2 &size, bool &hovered)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx)
        return false;

    TEVector2 pos = AllocateItem(size.x, size.y);

    TEVector2 mousePos = GetMousePos();
    hovered = !IsCurrentWindowClippedOut() && (mousePos.x >= pos.x && mousePos.x <= pos.x + size.x &&
                                               mousePos.y >= pos.y && mousePos.y <= pos.y + size.y);

    auto &input = ctx->GetInput();
    bool clicked = hovered && input.mousePressed[0];

    // Card background & border (ABGR: 0xAABBGGRR)
    uint32_t bgCol = hovered ? 0xFF3A2E28 : 0xFF221B18;
    ctx->GetDrawList().AddRoundedRect(ToForgeVec2(pos), ToForgeVec2(pos + size), 8.0f, bgCol);
    ctx->GetDrawList().AddBorder(ToForgeVec2(pos), ToForgeVec2(pos + size), 8.0f, 1.0f,
                                 hovered ? 0xFFF09050 : 0xFF3C302A);

    return clicked;
}

void ForgeUIAPI::EndProjectCard() {}

// -------------------------------------------------------------------------
// Next Window & Item Controls
// -------------------------------------------------------------------------
void ForgeUIAPI::SetNextWindowPos(const TEVector2 &pos, int cond, const TEVector2 &pivot)
{
    m_NextWindowPos = pos;
    m_HasNextWindowPos = true;
    m_NextWindowPosCond = cond;
}

void ForgeUIAPI::SetNextWindowSize(const TEVector2 &size, int cond)
{
    m_NextWindowSize = size;
    m_HasNextWindowSize = true;
    m_NextWindowSizeCond = cond;
}

void ForgeUIAPI::SetNextWindowContentSize(const TEVector2 &size) {}
void ForgeUIAPI::SetNextWindowDockID(unsigned int dockId, int cond) {}
void ForgeUIAPI::SetNextWindowViewport(unsigned int viewportId) {}
void ForgeUIAPI::SetNextItemWidth(float itemWidth)
{
    m_NextItemWidth = itemWidth;
    m_HasNextItemWidth = true;
}
void ForgeUIAPI::SetNextItemAllowOverlap() {}

// -------------------------------------------------------------------------
// State & Queries
// -------------------------------------------------------------------------
TEVector2 ForgeUIAPI::GetCursorPos()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->cursor - win->pos;
    return {0, 0};
}

void ForgeUIAPI::SetCursorPos(const TEVector2 &pos)
{
    auto *win = CurrentWindowLayout();
    if (win)
        win->cursor = win->pos + pos;
}

float ForgeUIAPI::GetCursorPosX()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->cursor.x - win->pos.x;
    return 0.0f;
}

float ForgeUIAPI::GetCursorPosY()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->cursor.y - win->pos.y;
    return 0.0f;
}

void ForgeUIAPI::SetCursorPosX(float x)
{
    auto *win = CurrentWindowLayout();
    if (win)
        win->cursor.x = win->pos.x + x;
}

void ForgeUIAPI::SetCursorPosY(float y)
{
    auto *win = CurrentWindowLayout();
    if (win)
        win->cursor.y = win->pos.y + y;
}

TEVector2 ForgeUIAPI::GetCursorScreenPos()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->cursor;
    return {0, 0};
}

void ForgeUIAPI::SetCursorScreenPos(const TEVector2 &pos)
{
    auto *win = CurrentWindowLayout();
    if (win)
        win->cursor = pos;
}

TEVector2 ForgeUIAPI::GetWindowSize()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->size;
    return m_NextWindowSize;
}

TEVector2 ForgeUIAPI::GetWindowPos()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->pos;
    return m_NextWindowPos;
}

float ForgeUIAPI::GetWindowWidth()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->size.x;
    return m_NextWindowSize.x;
}

float ForgeUIAPI::GetWindowHeight()
{
    auto *win = CurrentWindowLayout();
    if (win)
        return win->size.y;
    return m_NextWindowSize.y;
}

TEVector2 ForgeUIAPI::GetContentRegionAvail()
{
    auto *win = CurrentWindowLayout();
    if (!win)
        return TEVector2(static_cast<float>(m_Width), static_cast<float>(m_Height));

    float availW = 0.0f;
    if (win->columns.active)
        availW =
            win->columns.widths[win->columns.current] - (win->cursor.x - win->columns.startX[win->columns.current]);
    else
        availW = (win->pos.x + win->size.x) - win->cursor.x - win->padX;

    float availH = (win->pos.y + win->size.y) - win->cursor.y - win->padY;
    return TEVector2(Max(0.0f, availW), Max(0.0f, availH));
}

float ForgeUIAPI::GetFrameHeight() { return 20.0f; }
TEVector2 ForgeUIAPI::GetWindowContentRegionMin() { return {0, 0}; }
TEVector2 ForgeUIAPI::GetWindowContentRegionMax()
{
    return TEVector2(static_cast<float>(m_Width), static_cast<float>(m_Height));
}
void ForgeUIAPI::SetScrollHereY(float centerYRatio) {}
float ForgeUIAPI::GetScrollY() { return 0.0f; }
float ForgeUIAPI::GetScrollMaxY() { return 0.0f; }
void ForgeUIAPI::SetScrollY(float scrollY) {}
TEArray<unsigned int> ForgeUIAPI::GetInputQueueCharacters() { return {}; }
void ForgeUIAPI::ClearInputQueueCharacters() {}
TEVector2 ForgeUIAPI::GetMousePos() { return TEVector2(Input::GetMouseX(), Input::GetMouseY()); }

bool ForgeUIAPI::IsMouseDown(int button)
{
    if (button >= 0 && button < 3)
        return Input::IsMouseButtonPressed(static_cast<MouseCode>(button));
    return false;
}

bool ForgeUIAPI::IsMouseReleased(int button)
{
    if (button >= 0 && button < 3)
        return Input::GetMouseButtonUp(button);
    return false;
}

bool ForgeUIAPI::IsMouseClicked(int button, bool repeat)
{
    if (button >= 0 && button < 3)
        return Input::GetMouseButtonDown(button);
    return false;
}

bool ForgeUIAPI::IsMouseDoubleClicked(int button) { return false; }
bool ForgeUIAPI::IsMouseDragging(int button, float lock_threshold) { return false; }
TEVector2 ForgeUIAPI::GetMouseDragDelta(int button, float lock_threshold) { return {0, 0}; }
void ForgeUIAPI::ResetMouseDragDelta(int button) {}
bool ForgeUIAPI::IsAnyItemHovered() { return false; }
bool ForgeUIAPI::IsKeyPressed(int key) { return Input::IsKeyPressed(static_cast<KeyCode>(key)); }
double ForgeUIAPI::GetTime() { return 0.0; }

TEVector2 ForgeUIAPI::CalcTextSize(const TEString &text)
{
    if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
    {
        forge::ForgeVec2 sz = ctx->GetFont().MeasureText(text.c_str(), 12.5f);
        return FromForgeVec2(sz);
    }
    return {static_cast<float>(text.Length() * 6.5f), 13.0f};
}

bool ForgeUIAPI::IsItemDeactivatedAfterEdit() { return false; }
bool ForgeUIAPI::IsItemHovered(int flags)
{
    if (IsCurrentWindowClippedOut())
        return false;
    TEVector2 mp = GetMousePos();
    return (mp.x >= m_LastItemMin.x && mp.x <= m_LastItemMax.x && mp.y >= m_LastItemMin.y && mp.y <= m_LastItemMax.y);
}
bool ForgeUIAPI::IsItemActive()
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    return ctx && IsItemHovered() && ctx->GetInput().mouseDown[0];
}
bool ForgeUIAPI::IsItemFocused() { return IsItemActive(); }
bool ForgeUIAPI::IsItemClicked(int mouse_button)
{
    auto *ctx = static_cast<forge::ForgeContext *>(m_Context);
    if (!ctx || mouse_button < 0 || mouse_button > 2)
        return false;
    return IsItemHovered() && ctx->GetInput().mousePressed[mouse_button];
}
bool ForgeUIAPI::IsWindowHovered(int flags)
{
    auto *win = CurrentWindowLayout();
    if (!win || win->isClippedOut)
        return false;
    TEVector2 mp = GetMousePos();
    return (mp.x >= win->pos.x && mp.x <= win->pos.x + win->size.x && mp.y >= win->pos.y &&
            mp.y <= win->pos.y + win->size.y);
}
bool ForgeUIAPI::IsWindowFocused(int flags) { return IsWindowHovered(flags); }
bool ForgeUIAPI::IsWindowAppearing() { return false; }
TEVector2 ForgeUIAPI::GetItemRectMin() { return m_LastItemMin; }
TEVector2 ForgeUIAPI::GetItemRectSize() { return m_LastItemSize; }
TEVector2 ForgeUIAPI::GetItemRectMax() { return m_LastItemMax; }
void ForgeUIAPI::SetKeyboardFocusHere(int offset) {}
void ForgeUIAPI::SetClipboardText(const TEString &text) {}
TEString ForgeUIAPI::GetClipboardText() { return ""; }
void ForgeUIAPI::SetCaretColor(const TEVector4 &color) {}
TEVector4 ForgeUIAPI::GetCaretColor() { return {1, 1, 1, 1}; }
void ForgeUIAPI::SaveIniSettingsToDisk(const char *ini_filename) {}
void ForgeUIAPI::LoadIniSettingsFromDisk(const char *ini_filename) {}

// -------------------------------------------------------------------------
// DrawList Commands
// -------------------------------------------------------------------------
void ForgeUIAPI::DrawListAddLine(void *drawList, const TEVector2 &p1, const TEVector2 &p2, unsigned int color,
                                 float thickness)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (!dl)
        return;

    float th = (thickness > 0.0f) ? thickness : 1.0f;
    TEVector2 dir = p2 - p1;
    float len = Sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len < 0.0001f)
        return;

    TEVector2 normal(-dir.y / len, dir.x / len);
    TEVector2 offset = normal * (th * 0.5f);

    TEVector2 v0 = p1 - offset;
    TEVector2 v1 = p1 + offset;
    TEVector2 v2 = p2 + offset;
    TEVector2 v3 = p2 - offset;

    // Use min/max bounding quad for the line segment
    TEVector2 minPos(Min(Min(v0.x, v1.x), Min(v2.x, v3.x)), Min(Min(v0.y, v1.y), Min(v2.y, v3.y)));
    TEVector2 maxPos(Max(Max(v0.x, v1.x), Max(v2.x, v3.x)), Max(Max(v0.y, v1.y), Max(v2.y, v3.y)));
    dl->AddRect(ToForgeVec2(minPos), ToForgeVec2(maxPos), color);
}

void ForgeUIAPI::DrawListAddRect(void *drawList, const TEVector2 &p1, const TEVector2 &p2, unsigned int color,
                                 float rounding, int flags, float thickness)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        float th = (thickness > 0.0f) ? thickness : 1.0f;
        dl->AddBorder(ToForgeVec2(p1), ToForgeVec2(p2), rounding, th, color);
    }
}

void ForgeUIAPI::DrawListAddRectFilled(void *drawList, const TEVector2 &p1, const TEVector2 &p2, unsigned int color,
                                       float rounding)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        if (rounding > 0.0f)
            dl->AddRoundedRect(ToForgeVec2(p1), ToForgeVec2(p2), rounding, color);
        else
            dl->AddRect(ToForgeVec2(p1), ToForgeVec2(p2), color);
    }
}

void ForgeUIAPI::DrawListAddCircle(void *drawList, const TEVector2 &center, float radius, unsigned int color,
                                   int num_segments, float thickness)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        float th = (thickness > 0.0f) ? thickness : 1.0f;
        TEVector2 minPos(center.x - radius, center.y - radius);
        TEVector2 maxPos(center.x + radius, center.y + radius);
        dl->AddBorder(ToForgeVec2(minPos), ToForgeVec2(maxPos), radius, th, color);
    }
}

void ForgeUIAPI::DrawListAddCircleFilled(void *drawList, const TEVector2 &center, float radius, unsigned int color,
                                         int num_segments)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
        dl->AddCircle(ToForgeVec2(center), radius, color);
}

void ForgeUIAPI::DrawListAddText(void *drawList, const TEVector2 &pos, unsigned int color, const TEString &text)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
            ctx->GetFont().AppendTextToDrawList(dl, text.c_str(), ToForgeVec2(pos), 12.5f, color);
    }
}

void ForgeUIAPI::DrawListAddText(void *drawList, void *font, float fontSize, const TEVector2 &pos, unsigned int color,
                                 const TEString &text)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        if (auto *ctx = static_cast<forge::ForgeContext *>(m_Context))
            ctx->GetFont().AppendTextToDrawList(dl, text.c_str(), ToForgeVec2(pos), fontSize, color);
    }
}

void ForgeUIAPI::DrawListAddImage(void *drawList, void *texture_id, const TEVector2 &p_min, const TEVector2 &p_max,
                                  const TEVector2 &uv_min, const TEVector2 &uv_max, unsigned int col)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        uint64_t handle = reinterpret_cast<uintptr_t>(texture_id);
        dl->AddTexturedQuad(ToForgeVec2(p_min), ToForgeVec2(p_max), ToForgeVec2(uv_min), ToForgeVec2(uv_max), handle,
                            col);
    }
}

void ForgeUIAPI::DrawListAddBezierCubic(void *drawList, const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                        const TEVector2 &p4, unsigned int color, float thickness, int num_segments)
{
}

void ForgeUIAPI::DrawListPushClipRect(void *drawList, const TEVector2 &clip_rect_min, const TEVector2 &clip_rect_max,
                                      bool intersect_with_current_clip_rect)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
    {
        float minX = Clamp(clip_rect_min.x, 0.0f, static_cast<float>(m_Width));
        float minY = Clamp(clip_rect_min.y, 0.0f, static_cast<float>(m_Height));
        float maxX = Clamp(clip_rect_max.x, 0.0f, static_cast<float>(m_Width));
        float maxY = Clamp(clip_rect_max.y, 0.0f, static_cast<float>(m_Height));
        dl->PushClipRect(forge::ForgeVec4(minX, minY, maxX, maxY));
    }
}

void ForgeUIAPI::DrawListPopClipRect(void *drawList)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    if (dl)
        dl->PopClipRect();
}

void ForgeUIAPI::DrawListAddPolyline(void *drawList, const TEVector2 *points, int num_points, unsigned int color,
                                     int flags, float thickness)
{
}
void ForgeUIAPI::DrawListAddConvexPolyFilled(void *drawList, const TEVector2 *points, int num_points,
                                             unsigned int color)
{
}
void ForgeUIAPI::DrawListAddTriangleFilled(void *drawList, const TEVector2 &p1, const TEVector2 &p2,
                                           const TEVector2 &p3, unsigned int color)
{
}
void ForgeUIAPI::DrawListAddQuadFilled(void *drawList, const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                       const TEVector2 &p4, unsigned int color)
{
}
void ForgeUIAPI::DrawListPushTextureID(void *drawList, void *texture_id) {}
void *ForgeUIAPI::DrawListCreate() { return nullptr; }
void ForgeUIAPI::DrawListDestroy(void *drawList) {}
void ForgeUIAPI::DrawListRender(void *drawList, const TEVector2 &displaySize) {}
int ForgeUIAPI::DrawListGetVertexCount(void *drawList)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    return dl ? static_cast<int>(dl->GetVertexCount()) : 0;
}

int ForgeUIAPI::DrawListGetCommandCount(void *drawList)
{
    auto *dl = static_cast<forge::ForgeDrawList *>(drawList ? drawList : GetWindowDrawList());
    return dl ? static_cast<int>(dl->GetCommandCount()) : 0;
}

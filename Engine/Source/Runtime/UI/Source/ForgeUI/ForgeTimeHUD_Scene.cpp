#include "PreRequisites.h"
#include "TimeHUD.hpp"
#include "ForgeUIContextAccess.hpp"

#include <ForgeUI/Render/ForgeSceneBuffer.h>
#include <ForgeUI/Core/ForgeGpuAnim.h>
#include <ForgeUI/Core/ForgeID.h>

// =============================================================================
// TimeHUDScene (ForgeUI D-GUI 32 B/Primitive Retained GPU Buffer)
// =============================================================================
struct TimeHUDScene::Impl
{
    forge::ForgeSceneBuffer SceneBuffer;
    forge::ForgeGpuAnimTable AnimTable;

    explicit Impl(uint32_t initialCapacity) : SceneBuffer(initialCapacity) {}
};

TimeHUDScene::TimeHUDScene(uint32_t initialCapacity) : m_Impl(CreateScope<Impl>(initialCapacity)) {}
TimeHUDScene::~TimeHUDScene() = default;

void TimeHUDScene::Clear()
{
    m_Impl->SceneBuffer.Clear();
    m_Impl->AnimTable.Reset();
}

TimeHUDPrimitiveSlot TimeHUDScene::AllocSlot() { return m_Impl->SceneBuffer.AllocSlot(); }
void TimeHUDScene::FreeSlot(TimeHUDPrimitiveSlot slot) { m_Impl->SceneBuffer.FreeSlot(slot); }

bool TimeHUDScene::WriteRect(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size,
                             const TEColor &color, uint16_t animSlot)
{
    forge::ForgeGpuPrimitive prim =
        forge::ForgeGpuPrimitive::MakeRect(pos.x, pos.y, size.x, size.y, ForgeToColorU32(color));
    if (animSlot > 0)
        prim.SetAnimSlot(animSlot);
    return m_Impl->SceneBuffer.WriteSlot(slot, prim);
}

bool TimeHUDScene::WriteRoundedRect(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size,
                                    float radius, const TEColor &color, uint16_t animSlot)
{
    forge::ForgeGpuPrimitive prim =
        forge::ForgeGpuPrimitive::MakeRoundedRect(pos.x, pos.y, size.x, size.y, radius, ForgeToColorU32(color));
    if (animSlot > 0)
        prim.SetAnimSlot(animSlot);
    return m_Impl->SceneBuffer.WriteSlot(slot, prim);
}

bool TimeHUDScene::WriteRoundedRectWithBorder(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size,
                                              float radius, const TEColor &fillColor, float borderWidth,
                                              const TEColor &borderColor, uint16_t animSlot)
{
    forge::ForgeGpuPrimitive prim = forge::ForgeGpuPrimitive::MakeRoundedRectWithBorder(
        pos.x, pos.y, size.x, size.y, radius, ForgeToColorU32(fillColor), borderWidth, ForgeToColorU32(borderColor));
    if (animSlot > 0)
        prim.SetAnimSlot(animSlot);
    return m_Impl->SceneBuffer.WriteSlot(slot, prim);
}

bool TimeHUDScene::WriteCircle(TimeHUDPrimitiveSlot slot, const TEVector2 &center, float radius, const TEColor &color,
                               uint16_t animSlot)
{
    forge::ForgeGpuPrimitive prim =
        forge::ForgeGpuPrimitive::MakeCircle(center.x, center.y, radius, ForgeToColorU32(color));
    if (animSlot > 0)
        prim.SetAnimSlot(animSlot);
    return m_Impl->SceneBuffer.WriteSlot(slot, prim);
}

bool TimeHUDScene::WriteRadialGauge(TimeHUDPrimitiveSlot slot, const TEVector2 &center, float outerRadius,
                                    float innerRadius, float progress, const TEColor &color, float startAngleRad,
                                    bool clockwise, uint16_t animSlot)
{
    forge::ForgeGpuPrimitive prim = forge::ForgeGpuPrimitive::MakeRadialGauge(
        center.x, center.y, outerRadius, innerRadius, progress, ForgeToColorU32(color), startAngleRad, clockwise);
    if (animSlot > 0)
        prim.SetAnimSlot(animSlot);
    return m_Impl->SceneBuffer.WriteSlot(slot, prim);
}

uint16_t TimeHUDScene::TriggerAnimScalar(const TEString &id, float startVal, float targetVal, float startTime,
                                         float durationOrRate, TimeHUDAnimCurve curve, TimeHUDAnimField field)
{
    const forge::ForgeID fid = forge::HashString(id.c_str());
    return m_Impl->AnimTable.TriggerScalar(fid, startVal, targetVal, startTime, durationOrRate,
                                           static_cast<forge::ForgeGpuAnimCurve>(curve),
                                           static_cast<forge::ForgeGpuAnimField>(field));
}

uint16_t TimeHUDScene::TriggerAnimColor(const TEString &id, const TEColor &startCol, const TEColor &targetCol,
                                        float startTime, float durationOrRate, TimeHUDAnimCurve curve)
{
    const forge::ForgeID fid = forge::HashString(id.c_str());
    const float s[4] = {startCol.r, startCol.g, startCol.b, startCol.a};
    const float t[4] = {targetCol.r, targetCol.g, targetCol.b, targetCol.a};
    return m_Impl->AnimTable.Trigger(fid, s, t, startTime, durationOrRate,
                                     static_cast<forge::ForgeGpuAnimCurve>(curve), forge::ForgeGpuAnimField::Color);
}

void TimeHUDScene::ClearAnim(const TEString &id) { m_Impl->AnimTable.ClearByID(forge::HashString(id.c_str())); }

bool TimeHUDScene::HasActiveAnimations(float nowSeconds) const
{
    return m_Impl->AnimTable.HasActiveAnimations(nowSeconds);
}

uint32_t TimeHUDScene::LiveCount() const { return m_Impl->SceneBuffer.LiveCount(); }
uint32_t TimeHUDScene::ActiveSpan() const { return m_Impl->SceneBuffer.ActiveSpan(); }
bool TimeHUDScene::IsDirty() const { return m_Impl->SceneBuffer.IsDirty(); }

void TimeHUDScene::SyncAndRender(float gpuTimeSeconds)
{
    IForgeUIRenderBackend *backend = ForgeUIContextAccess::GetRenderBackend();
    if (!backend)
        return;

    const uint32_t span = m_Impl->SceneBuffer.ActiveSpan();
    if (span == 0)
        return;

    backend->SetGpuTime(gpuTimeSeconds);

    if (m_Impl->AnimTable.IsDirty())
    {
        backend->SyncGpuAnimSlots(m_Impl->AnimTable.Slots(), m_Impl->AnimTable.SlotCount());
        m_Impl->AnimTable.ClearDirty();
    }

    if (m_Impl->SceneBuffer.IsDirty())
    {
        backend->SyncSceneBuffer(m_Impl->SceneBuffer.Data(), span, m_Impl->SceneBuffer.DirtyRanges(),
                                 m_Impl->SceneBuffer.DirtyRangeCount());
        m_Impl->SceneBuffer.ClearDirty();
    }

    backend->RenderSceneBuffer(span);
}

// =============================================================================
// TimeHUD Runtime Static Facade (Zero TimeGUI Dependency)
// =============================================================================
UIDrawList TimeHUD::GetDrawList()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    UIDrawList dl;
    if (ctx)
        dl.NativeHandle = &ctx->GetDrawList();
    return dl;
}

UIRect TimeHUD::GetViewportRect()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return UIRect{0.0f, 0.0f, 1280.0f, 720.0f};
    return UIRect{0.0f, 0.0f, ctx->RootWidth(), ctx->RootHeight()};
}

void TimeHUD::PushViewportClip(const UIRect &rect)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->GetDrawList().PushClipRect(forge::ForgeVec4(rect.X, rect.Y, rect.X + rect.W, rect.Y + rect.H));
}

void TimeHUD::PopViewportClip()
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->GetDrawList().PopClipRect();
}

TEVector2 TimeHUD::GetMousePos()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ForgeFromVec2(ctx->GetInput().mousePos) : TEVector2(0.0f, 0.0f);
}

bool TimeHUD::IsMouseDown(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mouseDown[button] : false;
}

bool TimeHUD::IsMouseClicked(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mousePressed[button] : false;
}

bool TimeHUD::IsMouseReleased(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mouseReleased[button] : false;
}

float TimeHUD::GetDeltaTime()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetDeltaTime() : (1.0f / 60.0f);
}

double TimeHUD::GetTimeSeconds()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetTime() : 0.0;
}

uint64_t TimeHUD::HashID(const TEString &str) { return forge::HashString(str.c_str()); }

UITextureID TimeHUD::CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA)
{
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    return backend ? backend->CreateTexture(width, height, pixels, isRGBA) : 0u;
}

void TimeHUD::DestroyTexture(UITextureID texture)
{
    if (auto *backend = ForgeUIContextAccess::GetRenderBackend())
        backend->DestroyTexture(texture);
}

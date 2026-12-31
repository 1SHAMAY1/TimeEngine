#include "PreRequisites.h"
#include "TimeHUD.hpp"
#include "ForgeUIContextAccess.hpp"

#include <ForgeUI/Core/ForgeAnim.h>
#include <ForgeUI/Core/ForgeNav.h>
#include <ForgeUI/Core/ForgeSemantics.h>
#include <ForgeUI/Core/ForgeID.h>

// =============================================================================
// TimeHUDAnim (512-slot Exponential Decay & Critically Damped Spring Table)
// =============================================================================
struct TimeHUDAnim::Impl
{
    forge::ForgeAnimTable Table;
};

TimeHUDAnim::TimeHUDAnim() : m_Impl(CreateScope<Impl>()) {}
TimeHUDAnim::~TimeHUDAnim() = default;

void TimeHUDAnim::BeginFrame(uint64_t frameIndex) { m_Impl->Table.BeginFrame(frameIndex); }
void TimeHUDAnim::Reset() { m_Impl->Table.Reset(); }

float TimeHUDAnim::AnimateFloat(const TEString &id, float target, float speed, float dt)
{
    return m_Impl->Table.AnimateFloat(forge::HashString(id.c_str()), target, speed, dt);
}

float TimeHUDAnim::SpringFloat(const TEString &id, float target, float stiffness, float damping, float dt)
{
    return m_Impl->Table.SpringFloat(forge::HashString(id.c_str()), target, stiffness, damping, dt);
}

TEColor TimeHUDAnim::AnimateColor(const TEString &id, const TEColor &target, float speed, float dt)
{
    return ForgeFromColor(
        m_Impl->Table.AnimateColor(forge::HashString(id.c_str()), ForgeToColor(target), speed, dt));
}

void TimeHUDAnim::SetFloat(const TEString &id, float value, float velocity)
{
    m_Impl->Table.SetAnimFloat(forge::HashString(id.c_str()), value, velocity);
}

void TimeHUDAnim::ResetAnim(const TEString &id) { m_Impl->Table.ResetAnim(forge::HashString(id.c_str())); }

bool TimeHUDAnim::IsAnimating(const TEString &id) const
{
    return m_Impl->Table.IsAnimating(forge::HashString(id.c_str()));
}

size_t TimeHUDAnim::ActiveCount() const { return m_Impl->Table.ActiveCount(); }

// =============================================================================
// TimeHUDNav (Spatial Gamepad / Keyboard D-Pad Navigation)
// =============================================================================
struct TimeHUDNav::Impl
{
    forge::ForgeNavSystem Nav;
    forge::ForgeID FocusedID = forge::FORGE_INVALID_ID;
};

TimeHUDNav::TimeHUDNav() : m_Impl(CreateScope<Impl>()) {}
TimeHUDNav::~TimeHUDNav() = default;

void TimeHUDNav::BeginFrame() { m_Impl->Nav.BeginFrame(); }

void TimeHUDNav::Reset()
{
    m_Impl->Nav.Reset();
    m_Impl->FocusedID = forge::FORGE_INVALID_ID;
}

void TimeHUDNav::RegisterFocusable(uint64_t id, const UIRect &bounds)
{
    m_Impl->Nav.RegisterItem(id, ForgeToRect(bounds));
}

uint64_t TimeHUDNav::MoveFocus(uint64_t currentId, TimeHUDNavDir dir) const
{
    const forge::ForgeID next = m_Impl->Nav.MoveFocus(currentId, static_cast<forge::ForgeNavDir>(dir));
    if (next != forge::FORGE_INVALID_ID)
        m_Impl->FocusedID = next;
    return next;
}

bool TimeHUDNav::FindItemBounds(uint64_t id, UIRect &outBounds) const
{
    forge::ForgeRect r{};
    if (!m_Impl->Nav.FindItemBounds(id, r))
        return false;
    outBounds = ForgeFromRect(r);
    return true;
}

void TimeHUDNav::SetFocusRingMode(TimeHUDFocusRingMode mode)
{
    m_Impl->Nav.SetFocusRingMode(static_cast<forge::ForgeFocusRingMode>(mode));
}

TimeHUDFocusRingMode TimeHUDNav::GetFocusRingMode() const
{
    return static_cast<TimeHUDFocusRingMode>(m_Impl->Nav.GetFocusRingMode());
}

void TimeHUDNav::SetFocusedID(uint64_t id) { m_Impl->FocusedID = id; }
uint64_t TimeHUDNav::GetFocusedID() const { return m_Impl->FocusedID; }

void TimeHUDNav::DrawFocusRing(const UIRect &bounds, float cornerRadius) const
{
    if (m_Impl->Nav.GetFocusRingMode() == forge::ForgeFocusRingMode::Off)
        return;
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    forge::ForgeNavSystem::DrawFocusRing(ctx->GetDrawList(), ForgeToRect(bounds), cornerRadius, ctx->GetTheme());
}

// =============================================================================
// TimeHUDSemantics (Opt-In AccessKit-Style Sidecar, 0 Bytes When Disabled)
// =============================================================================
void TimeHUDSemantics::SetEnabled(bool enabled)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->EnableSemantics(enabled);
}

bool TimeHUDSemantics::IsEnabled()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->IsSemanticsEnabled() : false;
}

void TimeHUDSemantics::EmitNode(uint64_t id, uint64_t parentId, TimeHUDSemanticRole role, const UIRect &bounds,
                                const TEString &label, TimeHUDSemanticState state)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx || !ctx->IsSemanticsEnabled())
        return;
    ctx->GetSemantics().EmitNode(id, parentId, static_cast<forge::ForgeSemanticRole>(role), ForgeToRect(bounds),
                                 label.c_str(), static_cast<forge::ForgeSemanticState>(state));
}

uint32_t TimeHUDSemantics::GetNodeCount()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetSemantics().NodeCount() : 0u;
}

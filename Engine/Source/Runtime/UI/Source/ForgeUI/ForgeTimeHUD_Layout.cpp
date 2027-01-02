#include "PreRequisites.h"
#include "TimeHUD.hpp"
#include "ForgeUIContextAccess.hpp"

#include <ForgeUI/HUD/ForgeHUDBlueprint.h>

struct TimeHUDLayout::Impl
{
    forge::ForgeHUDBlueprint Layout;
    forge::ForgeHUDBindings Bindings;
};

TimeHUDLayout::TimeHUDLayout() : m_Impl(CreateScope<Impl>()) {}
TimeHUDLayout::~TimeHUDLayout() = default;

bool TimeHUDLayout::LoadFromFile(const TEString &path) { return m_Impl->Layout.LoadFromFile(path.c_str()); }

bool TimeHUDLayout::LoadFromMemory(const TEString &iniText) { return m_Impl->Layout.LoadFromMemory(iniText.c_str()); }

bool TimeHUDLayout::ReloadIfChanged() { return m_Impl->Layout.ReloadIfChanged(); }

void TimeHUDLayout::Clear()
{
    m_Impl->Layout.Clear();
    m_Impl->Bindings.Clear();
}

void TimeHUDLayout::ClearBindings() { m_Impl->Bindings.Clear(); }
void TimeHUDLayout::SetFloat(const TEString &key, float value) { m_Impl->Bindings.SetFloat(key.c_str(), value); }
void TimeHUDLayout::SetInt(const TEString &key, int32_t value) { m_Impl->Bindings.SetInt(key.c_str(), value); }
void TimeHUDLayout::SetBool(const TEString &key, bool value) { m_Impl->Bindings.SetBool(key.c_str(), value); }
void TimeHUDLayout::SetText(const TEString &key, const TEString &value)
{
    m_Impl->Bindings.SetText(key.c_str(), value.c_str());
}
void TimeHUDLayout::SetColor(const TEString &key, const TEColor &color)
{
    m_Impl->Bindings.SetColor(key.c_str(), ForgeToColor(color));
}
void TimeHUDLayout::SetTexture(const TEString &key, uint64_t handle)
{
    m_Impl->Bindings.SetTexture(key.c_str(), handle);
}

size_t TimeHUDLayout::GetNodeCount() const { return m_Impl->Layout.GetNodeCount(); }
TEString TimeHUDLayout::GetLastError() const { return TEString(m_Impl->Layout.GetLastError()); }
TEString TimeHUDLayout::GetSourcePath() const { return TEString(m_Impl->Layout.GetSourcePath()); }

void TimeHUDLayout::Render() const
{
    forge::ForgeContext *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    m_Impl->Layout.Render(ctx, m_Impl->Bindings);
}

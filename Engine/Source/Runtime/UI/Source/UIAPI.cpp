#include "PreRequisites.h"
#include "UIAPI.hpp"
#if !defined(TE_TARGET_UI_FORGEUI) || defined(TE_TARGET_UI_IMGUI)
#include "ImGui/ImGuiUIAPI.hpp"
#endif
#if defined(TE_TARGET_UI_FORGEUI)
#include "ForgeUI/ForgeUIAPI.hpp"
#endif

TEScope<UIAPI> UIAPI::Create(UIBackendType type)
{
    switch (type)
    {
    case UIBackendType::DearImGui:
#if !defined(TE_TARGET_UI_FORGEUI) || defined(TE_TARGET_UI_IMGUI)
        return CreateScope<ImGuiUIAPI>();
#else
        return nullptr;
#endif
    case UIBackendType::ForgeUI:
#if defined(TE_TARGET_UI_FORGEUI)
        return CreateScope<ForgeUIAPI>();
#else
        return nullptr;
#endif
    }
    return nullptr;
}

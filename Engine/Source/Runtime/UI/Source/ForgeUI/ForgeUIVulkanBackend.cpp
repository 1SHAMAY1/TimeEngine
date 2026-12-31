#include "PreRequisites.h"
#include "IForgeUIRenderBackend.hpp"
#include "Log.h"

TEScope<IForgeUIRenderBackend> CreateForgeUIVulkanBackend()
{
    TE_CORE_WARN(
        "[ForgeUI Vulkan] FORGE_HAS_VULKAN=0 (pending volk + precompiled SPIR-V in ForgeUI); using Null backend.");
    return CreateForgeUINullBackend();
}

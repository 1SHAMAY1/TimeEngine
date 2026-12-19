#include "PreRequisites.h"
#include "Core.h"
#include "Reflection/TEReflection.hpp"

static thread_local int32 s_PluginRegistrationDepth = 0;

TEReflectionRegistry &TEReflectionRegistry::Get()
{
    static TEReflectionRegistry s_Instance;
    return s_Instance;
}

void TEReflectionRegistry::SetRegistrationOwnerIsPlugin(bool isPlugin)
{
    if (isPlugin)
    {
        ++s_PluginRegistrationDepth;
    }
    else if (s_PluginRegistrationDepth > 0)
    {
        --s_PluginRegistrationDepth;
    }
}

bool TEReflectionRegistry::IsRegistrationOwnerPlugin() const
{
    return s_PluginRegistrationDepth > 0;
}

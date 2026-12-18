#include "PreRequisites.h"
#include "Core.h"
#include "Reflection/TEReflection.hpp"

TEReflectionRegistry &TEReflectionRegistry::Get()
{
    static TEReflectionRegistry s_Instance;
    return s_Instance;
}

#include "PreRequisites.h"
#include "{{INCLUDE_HEADER}}"

void {{CLASS_NAME}}::OnLoad()
{
    TE_CORE_INFO("Loaded module: {{CLASS_NAME}}");
}

void {{CLASS_NAME}}::OnUnload()
{
    TE_CORE_INFO("Unloaded module: {{CLASS_NAME}}");
}

TE_REGISTER_PLUGIN({{CLASS_NAME}})

#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"

static UIDragDropPayload ConvertForgePayload(const forge::ForgeDragDropPayload *p)
{
    UIDragDropPayload out{};
    if (!p || !p->active)
        return out;
    out.Type = TEString(p->type);
    out.Data = p->data;
    out.DataSize = p->dataSize;
    out.Active = p->active;
    return out;
}

bool ForgeTimeGUIBackend::BeginDragDropSource()
{
    return forge::BeginDragDropSource(ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::SetDragDropPayload(const TEString &type, const void *data, size_t size)
{
    return forge::SetDragDropPayload(type.c_str(), data, size, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::EndDragDropSource() { forge::EndDragDropSource(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::BeginDragDropTarget()
{
    return forge::BeginDragDropTarget(ForgeUIContextAccess::GetContext());
}

UIDragDropPayload ForgeTimeGUIBackend::AcceptDragDropPayload(const TEString &type)
{
    return ConvertForgePayload(forge::AcceptDragDropPayload(type.c_str(), ForgeUIContextAccess::GetContext()));
}

void ForgeTimeGUIBackend::EndDragDropTarget() { forge::EndDragDropTarget(ForgeUIContextAccess::GetContext()); }

UIDragDropPayload ForgeTimeGUIBackend::GetDragDropPayload()
{
    return ConvertForgePayload(forge::GetDragDropPayload(ForgeUIContextAccess::GetContext()));
}

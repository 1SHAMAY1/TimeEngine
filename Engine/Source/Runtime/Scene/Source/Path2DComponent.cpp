#include "PreRequisites.h"
#include "Path2DComponent.hpp"

void Path2DComponent::SetMode(int32 mode)
{
    if (mode < 0)
        mode = 0;
    if (mode > 2)
        mode = 2;
    Path.Mode = TECast<EPath2DMode>(mode);
    Path.MarkDirty();
}

void Path2DComponent::SetClosed(bool closed)
{
    Path.Closed = closed;
    Path.MarkDirty();
}

void Path2DComponent::SetCornerRadius(float32 radius)
{
    Path.CornerRadius = (radius > 0.0f) ? radius : 0.0f;
    Path.MarkDirty();
}

void Path2DComponent::SetDefaultWidth(float32 width)
{
    Path.DefaultWidth = (width > 0.0f) ? width : 0.0f;
    Path.MarkDirty();
}

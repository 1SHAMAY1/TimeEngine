#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "Math/TEPath2D.hpp"

// ============================================================================
// Path2DComponent — Generic 2D Spatial Path Authoring Component
// Zero PCG coupling: usable for AI patrols, moving platforms, camera rails,
// VFX ribbons, rivers, roads, and procedural inputs.
// ============================================================================
TE_CLASS(Component, DisplayName = "Path 2D Component", Category = "2D Gameplay")
class TE_API Path2DComponent
{
public:
    GENERATED_BODY(Path2DComponent)

    // Serialized cleanly as pipe-separated PathData line in SceneSerializer (mirrors TilemapComponent)
    TEPath2D Path;

    TE_PROPERTY(DisplayName = "Show In Editor")
    bool bShowInEditor = true;

    TE_PROPERTY(DisplayName = "Debug Color")
    TEColor DebugColor = TEColor(0.95f, 0.78f, 0.25f, 1.0f);

    Path2DComponent() = default;
    ~Path2DComponent() = default;

    // Component-specific TScript API (invoked directly on the component ObjectRef)
    TE_FUNCTION(CallInEditor, DisplayName = "Clear Path", Category = "Actions",
                Tooltip = "Removes all points, widths, and tags from this path")
    void Clear() { Path.Clear(); }

    TE_FUNCTION()
    int32 AddPoint(float32 x, float32 y) { return Path.AddPoint(TEVector2(x, y)); }

    TE_FUNCTION()
    int32 AddPointWithWidth(float32 x, float32 y, float32 width)
    {
        return Path.AddPointWithWidth(TEVector2(x, y), width);
    }

    TE_FUNCTION()
    void SetPoint(int32 index, float32 x, float32 y) { Path.SetPoint(index, TEVector2(x, y)); }

    TE_FUNCTION()
    void SetWidth(int32 index, float32 width) { Path.SetWidth(index, width); }

    TE_FUNCTION()
    void SetTag(int32 index, const TEString &tag) { Path.SetTag(index, tag); }

    TE_FUNCTION()
    TEString GetTag(int32 index) const { return Path.GetTag(index); }

    TE_FUNCTION()
    int32 GetPointCount() const { return Path.GetPointCount(); }

    TE_FUNCTION()
    float32 GetTotalLength() const { return Path.GetTotalLength(); }

    TE_FUNCTION()
    TEVector2 EvaluateAtDistance(float32 distance) const { return Path.EvaluateAtDistance(distance); }

    TE_FUNCTION()
    TEVector2 GetTangentAtDistance(float32 distance) const { return Path.GetTangentAtDistance(distance); }

    TE_FUNCTION()
    TEVector2 GetNormalAtDistance(float32 distance) const { return Path.GetNormalAtDistance(distance); }

    TE_FUNCTION()
    float32 GetWidthAtDistance(float32 distance) const { return Path.GetWidthAtDistance(distance); }

    TE_FUNCTION()
    float32 FindClosestDistance(float32 x, float32 y) const { return Path.FindClosestDistance(TEVector2(x, y)); }

    TE_FUNCTION()
    float32 DistanceTo(float32 x, float32 y) const { return Path.DistanceTo(TEVector2(x, y)); }

    TE_FUNCTION()
    void SetName(const TEString &name) { Path.Name = name; }

    TE_FUNCTION()
    const TEString &GetName() const { return Path.Name; }

    TE_FUNCTION()
    void SetMode(int32 mode);

    TE_FUNCTION()
    int32 GetMode() const { return TECast<int32>(Path.Mode); }

    TE_FUNCTION()
    void SetClosed(bool closed);

    TE_FUNCTION()
    bool IsClosed() const { return Path.Closed; }

    TE_FUNCTION()
    void SetCornerRadius(float32 radius);

    TE_FUNCTION()
    void SetDefaultWidth(float32 width);

    TEString SerializePathToLine() const { return Path.SerializeToLine(); }
    bool DeserializePathLine(const TEString &line) { return Path.DeserializeFromLine(line); }
};

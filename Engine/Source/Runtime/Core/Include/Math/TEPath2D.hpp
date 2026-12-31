#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"

TE_ENUM()
enum class EPath2DMode : uint8
{
    Linear = 0, // Exact polyline through Points
    Smooth = 1, // Centripetal Catmull-Rom curve directly through Points (zero manual tangents)
    Rounded = 2 // Corner-radius fillet polyline (clean 2D roads, corridors, walls)
};

// ============================================================================
// TEPath2D — Lean DOD 2D Spatial Path (Core Native Type)
// Zero per-point tangent/rotation/scale bloat. Optional Widths and Tags
// parallel arrays remain empty (zero allocation) unless populated.
// ============================================================================
struct TE_API TEPath2D
{
    TEString Name = "Path";
    EPath2DMode Mode = EPath2DMode::Linear;
    bool Closed = false;
    float32 CornerRadius = 16.0f;
    int32 SubdivisionsPerSeg = 8;
    float32 DefaultWidth = 1.0f;

    TEArray<TEVector2> Points;
    TEArray<float32> Widths; // Optional parallel array (empty = DefaultWidth everywhere)
    TEArray<TEString> Tags;  // Optional parallel array (empty = untagged)

    // Authoring
    void Clear();
    int32 AddPoint(const TEVector2 &pos);
    int32 AddPointWithWidth(const TEVector2 &pos, float32 width);
    void SetPoint(int32 index, const TEVector2 &pos);
    void SetWidth(int32 index, float32 width);
    void SetTag(int32 index, const TEString &tag);
    TEString GetTag(int32 index) const;
    float32 GetWidth(int32 index) const;
    int32 GetPointCount() const { return TECast<int32>(Points.Size()); }
    bool IsEmpty() const { return Points.IsEmpty(); }
    void MarkDirty() { m_CacheDirty = true; }

    // Cached arc-length LUT (lazily rebuilt only when dirty)
    void RebuildCache() const;
    float32 GetTotalLength() const;
    TEVector2 EvaluateAtDistance(float32 distance) const;
    TEVector2 EvaluateNormalized(float32 alpha) const;
    TEVector2 GetTangentAtDistance(float32 distance) const;
    TEVector2 GetNormalAtDistance(float32 distance) const;
    float32 GetWidthAtDistance(float32 distance) const;

    // Spatial queries (roads, rivers, patrol spacing, exclusions)
    float32 FindClosestDistance(const TEVector2 &point, TEVector2 *outClosest = nullptr) const;
    float32 DistanceTo(const TEVector2 &point) const;
    void SampleUniform(float32 spacing, TEArray<TEVector2> &outPositions) const;

    // Native pipe-separated serialization (matches TilemapComponent style)
    TEString SerializeToLine() const;
    bool DeserializeFromLine(const TEString &line);

private:
    float32 ResolvePointWidth(size_t index) const;
    void AppendSample(const TEVector2 &pos, float32 width) const;

    mutable TEArray<TEVector2> m_CachedSamples;
    mutable TEArray<float32> m_CachedCumLengths;
    mutable TEArray<float32> m_CachedWidths;
    mutable bool m_CacheDirty = true;
};

// Matches TECurve.hpp registration convention
TE_NATIVE_TYPE(TEPath2D)

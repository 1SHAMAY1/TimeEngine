#include "PreRequisites.h"
#include "Math/TEPath2D.hpp"
#include <math.h>
#include <stdlib.h>

static float32 PathVecDist(const TEVector2 &a, const TEVector2 &b)
{
    const float32 dx = b.x - a.x;
    const float32 dy = b.y - a.y;
    return sqrtf(dx * dx + dy * dy);
}

static TEVector2 PathVecLerp(const TEVector2 &a, const TEVector2 &b, float32 t)
{
    return TEVector2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

static TEVector2 PathVecNormalize(const TEVector2 &v, const TEVector2 &fallback)
{
    const float32 lenSq = v.x * v.x + v.y * v.y;
    if (lenSq <= 1e-8f)
        return fallback;
    const float32 inv = 1.0f / sqrtf(lenSq);
    return TEVector2(v.x * inv, v.y * inv);
}

static TEVector2 EvalCentripetalCatmullRom(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2,
                                           const TEVector2 &p3, float32 t)
{
    constexpr float32 kAlpha = 0.5f;
    constexpr float32 kMinDt = 1e-4f;

    auto stepT = [kAlpha, kMinDt](float32 prevT, const TEVector2 &a, const TEVector2 &b) -> float32
    {
        const float32 d = powf(PathVecDist(a, b), kAlpha);
        return prevT + (d > kMinDt ? d : kMinDt);
    };

    const float32 t0 = 0.0f;
    const float32 t1 = stepT(t0, p0, p1);
    const float32 t2 = stepT(t1, p1, p2);
    const float32 t3 = stepT(t2, p2, p3);
    const float32 u = t1 + (t2 - t1) * t;

    auto safeLerp = [](const TEVector2 &a, const TEVector2 &b, float32 ta, float32 tb, float32 x) -> TEVector2
    {
        const float32 denom = tb - ta;
        if (fabsf(denom) <= 1e-6f)
            return a;
        const float32 wa = (tb - x) / denom;
        const float32 wb = (x - ta) / denom;
        return TEVector2(a.x * wa + b.x * wb, a.y * wa + b.y * wb);
    };

    const TEVector2 a1 = safeLerp(p0, p1, t0, t1, u);
    const TEVector2 a2 = safeLerp(p1, p2, t1, t2, u);
    const TEVector2 a3 = safeLerp(p2, p3, t2, t3, u);

    const TEVector2 b1 = safeLerp(a1, a2, t0, t2, u);
    const TEVector2 b2 = safeLerp(a2, a3, t1, t3, u);

    return safeLerp(b1, b2, t1, t2, u);
}

static TEString SanitizePathToken(const TEString &s)
{
    TEString out;
    out.Reserve(s.Length());
    for (size_t i = 0; i < s.Length(); ++i)
    {
        const char ch = s[i];
        if (ch == '|' || ch == ',' || ch == ';' || ch == '\r' || ch == '\n')
            out += '_';
        else
            out += ch;
    }
    return out;
}

void TEPath2D::Clear()
{
    Points.Clear();
    Widths.Clear();
    Tags.Clear();
    m_CachedSamples.Clear();
    m_CachedCumLengths.Clear();
    m_CachedWidths.Clear();
    m_CacheDirty = true;
}

int32 TEPath2D::AddPoint(const TEVector2 &pos)
{
    Points.Add(pos);
    m_CacheDirty = true;
    return TECast<int32>(Points.Size() - 1);
}

int32 TEPath2D::AddPointWithWidth(const TEVector2 &pos, float32 width)
{
    const size_t newIdx = Points.Size();
    if (Widths.Size() < newIdx)
    {
        Widths.Reserve(newIdx + 1);
        while (Widths.Size() < newIdx)
            Widths.Add(DefaultWidth);
    }
    Points.Add(pos);
    Widths.Add(width);
    m_CacheDirty = true;
    return TECast<int32>(newIdx);
}

void TEPath2D::SetPoint(int32 index, const TEVector2 &pos)
{
    if (index < 0 || TECast<size_t>(index) >= Points.Size())
        return;
    Points[TECast<size_t>(index)] = pos;
    m_CacheDirty = true;
}

void TEPath2D::SetWidth(int32 index, float32 width)
{
    if (index < 0 || TECast<size_t>(index) >= Points.Size())
        return;
    const size_t idx = TECast<size_t>(index);
    if (Widths.Size() <= idx)
    {
        Widths.Reserve(Points.Size());
        while (Widths.Size() < Points.Size())
            Widths.Add(DefaultWidth);
    }
    Widths[idx] = width;
    m_CacheDirty = true;
}

void TEPath2D::SetTag(int32 index, const TEString &tag)
{
    if (index < 0 || TECast<size_t>(index) >= Points.Size())
        return;
    const size_t idx = TECast<size_t>(index);
    if (Tags.Size() <= idx)
    {
        Tags.Reserve(Points.Size());
        while (Tags.Size() < Points.Size())
            Tags.Add("");
    }
    Tags[idx] = tag;
}

TEString TEPath2D::GetTag(int32 index) const
{
    if (index < 0 || TECast<size_t>(index) >= Tags.Size())
        return "";
    return Tags[TECast<size_t>(index)];
}

float32 TEPath2D::GetWidth(int32 index) const
{
    if (index < 0)
        return DefaultWidth;
    return ResolvePointWidth(TECast<size_t>(index));
}

float32 TEPath2D::ResolvePointWidth(size_t index) const
{
    if (Widths.IsEmpty())
        return DefaultWidth;
    if (index < Widths.Size())
        return Widths[index];
    return Widths[Widths.Size() - 1];
}

void TEPath2D::AppendSample(const TEVector2 &pos, float32 width) const
{
    if (m_CachedSamples.IsEmpty())
    {
        m_CachedSamples.Add(pos);
        m_CachedCumLengths.Add(0.0f);
        if (!Widths.IsEmpty())
            m_CachedWidths.Add(width);
        return;
    }

    const TEVector2 &prev = m_CachedSamples[m_CachedSamples.Size() - 1];
    const float32 d = PathVecDist(prev, pos);
    if (d <= 1e-6f)
        return;

    const float32 total = m_CachedCumLengths[m_CachedCumLengths.Size() - 1] + d;
    m_CachedSamples.Add(pos);
    m_CachedCumLengths.Add(total);
    if (!Widths.IsEmpty())
        m_CachedWidths.Add(width);
}

void TEPath2D::RebuildCache() const
{
    m_CachedSamples.Clear();
    m_CachedCumLengths.Clear();
    m_CachedWidths.Clear();
    m_CacheDirty = false;

    const size_t n = Points.Size();
    if (n == 0)
        return;
    if (n == 1)
    {
        AppendSample(Points[0], ResolvePointWidth(0));
        return;
    }

    const int32 subdiv = (SubdivisionsPerSeg >= 1) ? ((SubdivisionsPerSeg <= 64) ? SubdivisionsPerSeg : 64) : 1;
    const size_t segCount = Closed ? n : (n - 1);

    if (Mode == EPath2DMode::Linear || n == 2)
    {
        m_CachedSamples.Reserve(segCount + 1);
        m_CachedCumLengths.Reserve(segCount + 1);
        if (!Widths.IsEmpty())
            m_CachedWidths.Reserve(segCount + 1);

        for (size_t i = 0; i < n; ++i)
            AppendSample(Points[i], ResolvePointWidth(i));
        if (Closed)
            AppendSample(Points[0], ResolvePointWidth(0));
        return;
    }

    if (Mode == EPath2DMode::Smooth)
    {
        const size_t totalSamples = segCount * TECast<size_t>(subdiv) + 1;
        m_CachedSamples.Reserve(totalSamples);
        m_CachedCumLengths.Reserve(totalSamples);
        if (!Widths.IsEmpty())
            m_CachedWidths.Reserve(totalSamples);

        for (size_t i = 0; i < segCount; ++i)
        {
            const size_t i1 = i;
            const size_t i2 = (i + 1) % n;
            TEVector2 p0;
            TEVector2 p3;

            if (Closed)
            {
                p0 = Points[(i + n - 1) % n];
                p3 = Points[(i + 2) % n];
            }
            else
            {
                p0 = (i == 0) ? TEVector2(Points[0].x * 2.0f - Points[1].x, Points[0].y * 2.0f - Points[1].y)
                              : Points[i - 1];
                p3 = (i + 2 >= n) ? TEVector2(Points[n - 1].x * 2.0f - Points[n - 2].x,
                                              Points[n - 1].y * 2.0f - Points[n - 2].y)
                                  : Points[i + 2];
            }

            const float32 w1 = ResolvePointWidth(i1);
            const float32 w2 = ResolvePointWidth(i2);
            const int32 stepEnd = (i + 1 == segCount) ? subdiv : (subdiv - 1);
            for (int32 s = 0; s <= stepEnd; ++s)
            {
                const float32 t = TECast<float32>(s) / TECast<float32>(subdiv);
                const TEVector2 p = EvalCentripetalCatmullRom(p0, Points[i1], Points[i2], p3, t);
                const float32 w = w1 + (w2 - w1) * t;
                AppendSample(p, w);
            }
        }
        return;
    }

    // EPath2DMode::Rounded — quadratic fillet corners clamped to adjacent half-lengths
    const float32 radius = (CornerRadius > 0.0f) ? CornerRadius : 0.0f;
    m_CachedSamples.Reserve(n * TECast<size_t>(subdiv + 2));
    m_CachedCumLengths.Reserve(n * TECast<size_t>(subdiv + 2));
    if (!Widths.IsEmpty())
        m_CachedWidths.Reserve(n * TECast<size_t>(subdiv + 2));

    if (!Closed)
        AppendSample(Points[0], ResolvePointWidth(0));

    TEVector2 firstCornerStart = Points[0];
    bool hasFirstCornerStart = false;
    const size_t startIdx = Closed ? 0 : 1;
    const size_t endIdx = Closed ? n : (n - 1);

    for (size_t i = startIdx; i < endIdx; ++i)
    {
        const TEVector2 &prev = Points[(i + n - 1) % n];
        const TEVector2 &curr = Points[i];
        const TEVector2 &next = Points[(i + 1) % n];
        const float32 wCurr = ResolvePointWidth(i);

        const float32 lenPrev = PathVecDist(prev, curr);
        const float32 lenNext = PathVecDist(curr, next);
        const float32 maxTrim = 0.49f * ((lenPrev < lenNext) ? lenPrev : lenNext);
        const float32 trim = (radius < maxTrim) ? radius : maxTrim;

        if (trim <= 1e-4f || lenPrev <= 1e-5f || lenNext <= 1e-5f)
        {
            if (Closed && !hasFirstCornerStart)
            {
                firstCornerStart = curr;
                hasFirstCornerStart = true;
            }
            AppendSample(curr, wCurr);
            continue;
        }

        const TEVector2 dirPrev = PathVecNormalize(TEVector2(prev.x - curr.x, prev.y - curr.y), TEVector2(1.0f, 0.0f));
        const TEVector2 dirNext = PathVecNormalize(TEVector2(next.x - curr.x, next.y - curr.y), TEVector2(1.0f, 0.0f));
        const TEVector2 pIn(curr.x + dirPrev.x * trim, curr.y + dirPrev.y * trim);
        const TEVector2 pOut(curr.x + dirNext.x * trim, curr.y + dirNext.y * trim);

        if (Closed && !hasFirstCornerStart)
        {
            firstCornerStart = pIn;
            hasFirstCornerStart = true;
        }

        for (int32 s = 0; s <= subdiv; ++s)
        {
            const float32 t = TECast<float32>(s) / TECast<float32>(subdiv);
            const float32 u = 1.0f - t;
            const TEVector2 q(u * u * pIn.x + 2.0f * u * t * curr.x + t * t * pOut.x,
                              u * u * pIn.y + 2.0f * u * t * curr.y + t * t * pOut.y);
            AppendSample(q, wCurr);
        }
    }

    if (Closed)
    {
        if (hasFirstCornerStart)
            AppendSample(firstCornerStart, ResolvePointWidth(0));
    }
    else
    {
        AppendSample(Points[n - 1], ResolvePointWidth(n - 1));
    }
}

float32 TEPath2D::GetTotalLength() const
{
    if (m_CacheDirty)
        RebuildCache();
    if (m_CachedCumLengths.IsEmpty())
        return 0.0f;
    return m_CachedCumLengths[m_CachedCumLengths.Size() - 1];
}

TEVector2 TEPath2D::EvaluateAtDistance(float32 distance) const
{
    if (m_CacheDirty)
        RebuildCache();
    const size_t n = m_CachedSamples.Size();
    if (n == 0)
        return TEVector2(0.0f, 0.0f);
    if (n == 1)
        return m_CachedSamples[0];

    const float32 total = m_CachedCumLengths[n - 1];
    if (total <= 1e-6f)
        return m_CachedSamples[0];

    if (Closed)
    {
        distance = fmodf(distance, total);
        if (distance < 0.0f)
            distance += total;
    }
    else
    {
        if (distance <= 0.0f)
            return m_CachedSamples[0];
        if (distance >= total)
            return m_CachedSamples[n - 1];
    }

    // Binary search segment containing distance
    size_t lo = 0;
    size_t hi = n - 1;
    while (lo + 1 < hi)
    {
        const size_t mid = (lo + hi) / 2;
        if (m_CachedCumLengths[mid] <= distance)
            lo = mid;
        else
            hi = mid;
    }

    const float32 d0 = m_CachedCumLengths[lo];
    const float32 d1 = m_CachedCumLengths[hi];
    const float32 segLen = d1 - d0;
    const float32 t = (segLen > 1e-6f) ? ((distance - d0) / segLen) : 0.0f;
    return PathVecLerp(m_CachedSamples[lo], m_CachedSamples[hi], t);
}

TEVector2 TEPath2D::EvaluateNormalized(float32 alpha) const
{
    if (alpha < 0.0f)
        alpha = 0.0f;
    if (alpha > 1.0f)
        alpha = 1.0f;
    return EvaluateAtDistance(alpha * GetTotalLength());
}

TEVector2 TEPath2D::GetTangentAtDistance(float32 distance) const
{
    const float32 total = GetTotalLength();
    if (total <= 1e-6f)
        return TEVector2(1.0f, 0.0f);
    const float32 eps = (total * 0.005f < 0.5f) ? (total * 0.005f) : 0.5f;
    const TEVector2 a = EvaluateAtDistance(distance - eps);
    const TEVector2 b = EvaluateAtDistance(distance + eps);
    return PathVecNormalize(TEVector2(b.x - a.x, b.y - a.y), TEVector2(1.0f, 0.0f));
}

TEVector2 TEPath2D::GetNormalAtDistance(float32 distance) const
{
    const TEVector2 t = GetTangentAtDistance(distance);
    return TEVector2(-t.y, t.x);
}

float32 TEPath2D::GetWidthAtDistance(float32 distance) const
{
    if (Widths.IsEmpty())
        return DefaultWidth;
    if (m_CacheDirty)
        RebuildCache();
    const size_t n = m_CachedWidths.Size();
    if (n == 0)
        return DefaultWidth;
    if (n == 1)
        return m_CachedWidths[0];

    const float32 total = m_CachedCumLengths[n - 1];
    if (total <= 1e-6f)
        return m_CachedWidths[0];

    if (Closed)
    {
        distance = fmodf(distance, total);
        if (distance < 0.0f)
            distance += total;
    }
    else
    {
        if (distance <= 0.0f)
            return m_CachedWidths[0];
        if (distance >= total)
            return m_CachedWidths[n - 1];
    }

    size_t lo = 0;
    size_t hi = n - 1;
    while (lo + 1 < hi)
    {
        const size_t mid = (lo + hi) / 2;
        if (m_CachedCumLengths[mid] <= distance)
            lo = mid;
        else
            hi = mid;
    }

    const float32 d0 = m_CachedCumLengths[lo];
    const float32 d1 = m_CachedCumLengths[hi];
    const float32 segLen = d1 - d0;
    const float32 t = (segLen > 1e-6f) ? ((distance - d0) / segLen) : 0.0f;
    return m_CachedWidths[lo] + (m_CachedWidths[hi] - m_CachedWidths[lo]) * t;
}

float32 TEPath2D::FindClosestDistance(const TEVector2 &point, TEVector2 *outClosest) const
{
    if (m_CacheDirty)
        RebuildCache();
    const size_t n = m_CachedSamples.Size();
    if (n == 0)
    {
        if (outClosest)
            *outClosest = TEVector2(0.0f, 0.0f);
        return 0.0f;
    }
    if (n == 1)
    {
        if (outClosest)
            *outClosest = m_CachedSamples[0];
        return 0.0f;
    }

    float32 bestDistSq = 1e30f;
    float32 bestAlong = 0.0f;
    TEVector2 bestPt = m_CachedSamples[0];

    for (size_t i = 0; i + 1 < n; ++i)
    {
        const TEVector2 &a = m_CachedSamples[i];
        const TEVector2 &b = m_CachedSamples[i + 1];
        const float32 abx = b.x - a.x;
        const float32 aby = b.y - a.y;
        const float32 abLenSq = abx * abx + aby * aby;
        float32 t = 0.0f;
        if (abLenSq > 1e-8f)
            t = ((point.x - a.x) * abx + (point.y - a.y) * aby) / abLenSq;
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;

        const TEVector2 proj(a.x + abx * t, a.y + aby * t);
        const float32 dx = point.x - proj.x;
        const float32 dy = point.y - proj.y;
        const float32 distSq = dx * dx + dy * dy;
        if (distSq < bestDistSq)
        {
            bestDistSq = distSq;
            bestPt = proj;
            bestAlong = m_CachedCumLengths[i] + (m_CachedCumLengths[i + 1] - m_CachedCumLengths[i]) * t;
        }
    }

    if (outClosest)
        *outClosest = bestPt;
    return bestAlong;
}

float32 TEPath2D::DistanceTo(const TEVector2 &point) const
{
    if (m_CacheDirty)
        RebuildCache();
    if (m_CachedSamples.IsEmpty())
        return 0.0f;
    TEVector2 closest;
    FindClosestDistance(point, &closest);
    return PathVecDist(point, closest);
}

void TEPath2D::SampleUniform(float32 spacing, TEArray<TEVector2> &outPositions) const
{
    outPositions.Clear();
    if (m_CacheDirty)
        RebuildCache();
    if (m_CachedSamples.IsEmpty())
        return;

    const float32 total = GetTotalLength();
    if (spacing <= 1e-4f || total <= 1e-4f)
    {
        outPositions.Add(m_CachedSamples[0]);
        return;
    }

    const int32 maxSteps = 16384;
    int32 step = 0;
    for (float32 d = 0.0f; d <= total && step < maxSteps; d += spacing, ++step)
    {
        if (Closed && d >= total - 1e-4f)
            break;
        outPositions.Add(EvaluateAtDistance(d));
    }
}

TEString TEPath2D::SerializeToLine() const
{
    TEString out = SanitizePathToken(Name) + "|";
    out += TEString::FromInt(TECast<int32>(Mode)) + "|";
    out += (Closed ? "1|" : "0|");
    out += TEString::FromFloat(CornerRadius, 3) + "|";
    out += TEString::FromInt(SubdivisionsPerSeg) + "|";
    out += TEString::FromFloat(DefaultWidth, 3) + "|";

    for (size_t i = 0; i < Points.Size(); ++i)
    {
        if (i > 0)
            out += ";";
        out += TEString::FromFloat(Points[i].x, 3) + "," + TEString::FromFloat(Points[i].y, 3);
    }
    out += "|";

    for (size_t i = 0; i < Widths.Size(); ++i)
    {
        if (i > 0)
            out += ",";
        out += TEString::FromFloat(Widths[i], 3);
    }
    out += "|";

    for (size_t i = 0; i < Tags.Size(); ++i)
    {
        if (i > 0)
            out += ",";
        out += SanitizePathToken(Tags[i]);
    }
    return out;
}

bool TEPath2D::DeserializeFromLine(const TEString &line)
{
    TEArray<TEString> parts = line.Trim().Split('|');
    if (parts.Size() < 7)
        return false;

    Clear();
    Name = parts[0].Trim();
    int32 modeInt = atoi(parts[1].Trim().c_str());
    if (modeInt < 0)
        modeInt = 0;
    if (modeInt > 2)
        modeInt = 2;
    Mode = TECast<EPath2DMode>(modeInt);
    Closed = (atoi(parts[2].Trim().c_str()) != 0);
    CornerRadius = TECast<float32>(atof(parts[3].Trim().c_str()));
    SubdivisionsPerSeg = atoi(parts[4].Trim().c_str());
    if (SubdivisionsPerSeg < 1)
        SubdivisionsPerSeg = 1;
    DefaultWidth = TECast<float32>(atof(parts[5].Trim().c_str()));

    TEString ptsStr = parts[6].Trim();
    if (!ptsStr.IsEmpty())
    {
        TEArray<TEString> ptTokens = ptsStr.Split(';');
        for (size_t i = 0; i < ptTokens.Size(); ++i)
        {
            TEArray<TEString> xy = ptTokens[i].Trim().Split(',');
            if (xy.Size() >= 2)
            {
                Points.Add(
                    TEVector2(TECast<float32>(atof(xy[0].c_str())), TECast<float32>(atof(xy[1].c_str()))));
            }
        }
    }

    if (parts.Size() >= 8 && !parts[7].Trim().IsEmpty())
    {
        TEArray<TEString> wTokens = parts[7].Trim().Split(',');
        for (size_t i = 0; i < wTokens.Size(); ++i)
            Widths.Add(TECast<float32>(atof(wTokens[i].c_str())));
    }

    if (parts.Size() >= 9 && !parts[8].Trim().IsEmpty())
    {
        TEArray<TEString> tTokens = parts[8].Trim().Split(',');
        for (size_t i = 0; i < tTokens.Size(); ++i)
            Tags.Add(tTokens[i].Trim());
    }

    m_CacheDirty = true;
    return true;
}

#include "PreRequisites.h"
#include "Math/TECurve.hpp"
#include "Utils/TEFileSystem.hpp"
#include <cstdlib>
#include <math.h>

static TEString TrimCurve(const TEString &s)
{
    size_t start = 0;
    while (start < s.Length() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n'))
        ++start;
    size_t end = s.Length();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
        --end;
    return s.Substr(start, end - start);
}

static TEArray<TEString> SplitCurvePipe(const TEString &s)
{
    TEArray<TEString> parts;
    size_t pos = 0;
    while (pos <= s.Length())
    {
        size_t next = s.Find("|", pos);
        if (next == TEString::npos)
        {
            parts.Add(TrimCurve(s.Substr(pos)));
            break;
        }
        parts.Add(TrimCurve(s.Substr(pos, next - pos)));
        pos = next + 1;
    }
    return parts;
}

static const char *InterpModeToStr(ECurveInterpMode m)
{
    switch (m)
    {
    case ECurveInterpMode::Constant:
        return "Constant";
    case ECurveInterpMode::CubicBezier:
        return "CubicBezier";
    default:
        return "Linear";
    }
}

static ECurveInterpMode StrToInterpMode(const TEString &s)
{
    if (s == "Constant")
        return ECurveInterpMode::Constant;
    if (s == "CubicBezier")
        return ECurveInterpMode::CubicBezier;
    return ECurveInterpMode::Linear;
}

// ---- TECurveFloat ----
void TECurveFloat::Clear() { Keys.Clear(); }

void TECurveFloat::AddKey(float32 time, float32 value, ECurveInterpMode mode, float32 arriveTangent,
                          float32 leaveTangent)
{
    TECurveKey k;
    k.Time = time;
    k.Value = value;
    k.InterpMode = mode;
    k.ArriveTangent = arriveTangent;
    k.LeaveTangent = leaveTangent;
    Keys.Add(k);
    SortKeys();
}

void TECurveFloat::SortKeys()
{
    // Insertion sort — zero allocations, fast for typical curve key counts
    for (size_t i = 1; i < Keys.Size(); ++i)
    {
        TECurveKey key = Keys[i];
        size_t j = i;
        while (j > 0 && Keys[j - 1].Time > key.Time)
        {
            Keys[j] = Keys[j - 1];
            --j;
        }
        Keys[j] = key;
    }
}

float32 TECurveFloat::Evaluate(float32 time) const
{
    const size_t n = Keys.Size();
    if (n == 0)
        return 0.0f;
    if (n == 1)
        return Keys[0].Value;

    const float32 tMin = Keys[0].Time;
    const float32 tMax = Keys[n - 1].Time;
    const float32 span = tMax - tMin;

    if (time <= tMin)
    {
        if (Extrapolation == ECurveExtrapolation::Clamp || span <= 0.00001f)
            return Keys[0].Value;
    }
    if (time >= tMax)
    {
        if (Extrapolation == ECurveExtrapolation::Clamp || span <= 0.00001f)
            return Keys[n - 1].Value;
    }

    if (span > 0.00001f && (time < tMin || time > tMax))
    {
        float32 offset = time - tMin;
        if (Extrapolation == ECurveExtrapolation::Loop)
        {
            float32 mod = fmodf(offset, span);
            if (mod < 0.0f)
                mod += span;
            time = tMin + mod;
        }
        else if (Extrapolation == ECurveExtrapolation::PingPong)
        {
            float32 twoSpan = span * 2.0f;
            float32 mod = fmodf(offset, twoSpan);
            if (mod < 0.0f)
                mod += twoSpan;
            time = (mod <= span) ? (tMin + mod) : (tMax - (mod - span));
        }
    }

    // Binary search for segment [lo, lo + 1]
    size_t lo = 0;
    size_t hi = n - 1;
    while (lo + 1 < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (Keys[mid].Time <= time)
            lo = mid;
        else
            hi = mid;
    }

    const TECurveKey &k0 = Keys[lo];
    const TECurveKey &k1 = Keys[lo + 1];
    float32 dt = k1.Time - k0.Time;
    if (dt <= 0.00001f || k0.InterpMode == ECurveInterpMode::Constant)
        return k0.Value;

    float32 u = (time - k0.Time) / dt;
    if (k0.InterpMode == ECurveInterpMode::Linear)
    {
        return k0.Value + (k1.Value - k0.Value) * u;
    }

    // Cubic Hermite / Bezier spline evaluation
    float32 u2 = u * u;
    float32 u3 = u2 * u;
    float32 h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
    float32 h10 = u3 - 2.0f * u2 + u;
    float32 h01 = -2.0f * u3 + 3.0f * u2;
    float32 h11 = u3 - u2;
    return h00 * k0.Value + h10 * (k0.LeaveTangent * dt) + h01 * k1.Value + h11 * (k1.ArriveTangent * dt);
}

float32 TECurveFloat::EvaluateNormalized(float32 alpha) const
{
    if (Keys.IsEmpty())
        return 0.0f;
    float32 tMin = Keys[0].Time;
    float32 tMax = Keys[Keys.Size() - 1].Time;
    float32 clamped = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
    return Evaluate(tMin + (tMax - tMin) * clamped);
}

// ---- TECurveVector ----
void TECurveVector::Clear()
{
    X.Clear();
    Y.Clear();
    Z.Clear();
}

void TECurveVector::AddKey(float32 time, const TEVector &value, ECurveInterpMode mode)
{
    X.AddKey(time, value.x, mode);
    Y.AddKey(time, value.y, mode);
    Z.AddKey(time, value.z, mode);
}

TEVector TECurveVector::Evaluate(float32 time) const
{
    return TEVector(X.Evaluate(time), Y.Evaluate(time), Z.Evaluate(time));
}

TEVector TECurveVector::EvaluateNormalized(float32 alpha) const
{
    return TEVector(X.EvaluateNormalized(alpha), Y.EvaluateNormalized(alpha), Z.EvaluateNormalized(alpha));
}

// ---- TECurveColor ----
void TECurveColor::Clear()
{
    R.Clear();
    G.Clear();
    B.Clear();
    A.Clear();
}

void TECurveColor::AddKey(float32 time, const TEColor &value, ECurveInterpMode mode)
{
    R.AddKey(time, value.r, mode);
    G.AddKey(time, value.g, mode);
    B.AddKey(time, value.b, mode);
    A.AddKey(time, value.a, mode);
}

TEColor TECurveColor::Evaluate(float32 time) const
{
    return TEColor(R.Evaluate(time), G.Evaluate(time), B.Evaluate(time), A.Evaluate(time));
}

TEColor TECurveColor::EvaluateNormalized(float32 alpha) const
{
    return TEColor(R.EvaluateNormalized(alpha), G.EvaluateNormalized(alpha), B.EvaluateNormalized(alpha),
                   A.EvaluateNormalized(alpha));
}

// ---- TECurveFloatAsset ----
bool TECurveFloatAsset::SaveToFile(const TEString &filePath) const
{
    TEString out = "CurveFloat: " + Name + "\n";
    for (size_t i = 0; i < Curve.Keys.Size(); ++i)
    {
        const TECurveKey &k = Curve.Keys[i];
        out += "Key: " + TEString::FromFloat(k.Time) + " | " + TEString::FromFloat(k.Value) + " | " +
               TEString::FromFloat(k.ArriveTangent) + " | " + TEString::FromFloat(k.LeaveTangent) + " | " +
               TEString(InterpModeToStr(k.InterpMode)) + "\n";
    }
    return TEFileSystem::WriteAllText(filePath, out);
}

bool TECurveFloatAsset::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    Curve.Clear();
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = TrimCurve(rawLine);
                                  if (line.IsEmpty() || line.StartsWith("//"))
                                      return true;
                                  size_t colon = line.Find(":");
                                  if (colon == TEString::npos)
                                      return true;
                                  TEString key = TrimCurve(line.Substr(0, colon));
                                  TEString val = TrimCurve(line.Substr(colon + 1));
                                  if (key == "CurveFloat")
                                  {
                                      Name = val;
                                  }
                                  else if (key == "Key")
                                  {
                                      TEArray<TEString> p = SplitCurvePipe(val);
                                      if (p.Size() >= 2)
                                      {
                                          float32 t = static_cast<float32>(atof(p[0].c_str()));
                                          float32 v = static_cast<float32>(atof(p[1].c_str()));
                                          float32 arr = p.Size() >= 3 ? static_cast<float32>(atof(p[2].c_str())) : 0.0f;
                                          float32 lve = p.Size() >= 4 ? static_cast<float32>(atof(p[3].c_str())) : 0.0f;
                                          ECurveInterpMode m =
                                              p.Size() >= 5 ? StrToInterpMode(p[4]) : ECurveInterpMode::Linear;
                                          Curve.AddKey(t, v, m, arr, lve);
                                      }
                                  }
                                  return true;
                              });
    return true;
}

bool TECurveVectorAsset::SaveToFile(const TEString &filePath) const
{
    TEString out = "CurveVector: " + Name + "\n";
    for (size_t i = 0; i < Curve.X.Keys.Size(); ++i)
    {
        float32 t = Curve.X.Keys[i].Time;
        TEVector v = Curve.Evaluate(t);
        out += "Key: " + TEString::FromFloat(t) + " | " + TEString::FromFloat(v.x) + " | " + TEString::FromFloat(v.y) +
               " | " + TEString::FromFloat(v.z) + "\n";
    }
    return TEFileSystem::WriteAllText(filePath, out);
}

bool TECurveVectorAsset::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    Curve.Clear();
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = TrimCurve(rawLine);
                                  if (line.IsEmpty() || line.StartsWith("//"))
                                      return true;
                                  size_t colon = line.Find(":");
                                  if (colon == TEString::npos)
                                      return true;
                                  TEString key = TrimCurve(line.Substr(0, colon));
                                  TEString val = TrimCurve(line.Substr(colon + 1));
                                  if (key == "CurveVector")
                                      Name = val;
                                  else if (key == "Key")
                                  {
                                      TEArray<TEString> p = SplitCurvePipe(val);
                                      if (p.Size() >= 4)
                                      {
                                          Curve.AddKey(static_cast<float32>(atof(p[0].c_str())),
                                                       TEVector(static_cast<float32>(atof(p[1].c_str())),
                                                                static_cast<float32>(atof(p[2].c_str())),
                                                                static_cast<float32>(atof(p[3].c_str()))));
                                      }
                                  }
                                  return true;
                              });
    return true;
}

bool TECurveColorAsset::SaveToFile(const TEString &filePath) const
{
    TEString out = "CurveColor: " + Name + "\n";
    for (size_t i = 0; i < Curve.R.Keys.Size(); ++i)
    {
        float32 t = Curve.R.Keys[i].Time;
        TEColor c = Curve.Evaluate(t);
        out += "Key: " + TEString::FromFloat(t) + " | " + TEString::FromFloat(c.r) + " | " + TEString::FromFloat(c.g) +
               " | " + TEString::FromFloat(c.b) + " | " + TEString::FromFloat(c.a) + "\n";
    }
    return TEFileSystem::WriteAllText(filePath, out);
}

bool TECurveColorAsset::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    Curve.Clear();
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = TrimCurve(rawLine);
                                  if (line.IsEmpty() || line.StartsWith("//"))
                                      return true;
                                  size_t colon = line.Find(":");
                                  if (colon == TEString::npos)
                                      return true;
                                  TEString key = TrimCurve(line.Substr(0, colon));
                                  TEString val = TrimCurve(line.Substr(colon + 1));
                                  if (key == "CurveColor")
                                      Name = val;
                                  else if (key == "Key")
                                  {
                                      TEArray<TEString> p = SplitCurvePipe(val);
                                      if (p.Size() >= 5)
                                      {
                                          Curve.AddKey(static_cast<float32>(atof(p[0].c_str())),
                                                       TEColor(static_cast<float32>(atof(p[1].c_str())),
                                                               static_cast<float32>(atof(p[2].c_str())),
                                                               static_cast<float32>(atof(p[3].c_str())),
                                                               static_cast<float32>(atof(p[4].c_str()))));
                                      }
                                  }
                                  return true;
                              });
    return true;
}

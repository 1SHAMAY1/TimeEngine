#include "PreRequisites.h"
#include "Math/TECurve.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include <math.h>

TE_TEST_CASE(CurveSystem, NativeTypeRegistry_RegistersCurveTypes)
{
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TECurveFloat"));
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TECurveVector"));
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TECurveColor"));
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TERuntimeFloatCurve"));
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TERuntimeVectorCurve"));
    TE_CHECK(TENativeTypeRegistry::Get().IsRegistered("TERuntimeColorCurve"));
}

TE_TEST_CASE(CurveSystem, FloatBezierAndLinearEvaluation)
{
    TECurveFloat c;
    c.AddKey(0.0f, 0.0f, ECurveInterpMode::Linear);
    c.AddKey(1.0f, 10.0f, ECurveInterpMode::Linear);
    TE_CHECK(fabsf(c.Evaluate(0.0f) - 0.0f) < 0.001f);
    TE_CHECK(fabsf(c.Evaluate(0.5f) - 5.0f) < 0.001f);
    TE_CHECK(fabsf(c.Evaluate(1.0f) - 10.0f) < 0.001f);
    TE_CHECK(fabsf(c.Evaluate(2.0f) - 10.0f) < 0.001f); // Clamp

    // Loop extrapolation
    c.Extrapolation = ECurveExtrapolation::Loop;
    TE_CHECK(fabsf(c.Evaluate(1.5f) - 5.0f) < 0.001f);
}

TE_TEST_CASE(CurveSystem, VectorAndColorSampling)
{
    TECurveVector cv;
    cv.AddKey(0.0f, TEVector(0.0f, 0.0f, 0.0f));
    cv.AddKey(1.0f, TEVector(2.0f, 4.0f, 6.0f));
    TEVector v = cv.Evaluate(0.5f);
    TE_CHECK(fabsf(v.x - 1.0f) < 0.001f);
    TE_CHECK(fabsf(v.y - 2.0f) < 0.001f);
    TE_CHECK(fabsf(v.z - 3.0f) < 0.001f);

    TECurveColor cc;
    cc.AddKey(0.0f, TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    cc.AddKey(1.0f, TEColor(0.0f, 1.0f, 0.0f, 0.0f));
    TEColor col = cc.Evaluate(0.5f);
    TE_CHECK(fabsf(col.r - 0.5f) < 0.001f);
    TE_CHECK(fabsf(col.g - 0.5f) < 0.001f);
    TE_CHECK(fabsf(col.a - 0.5f) < 0.001f);
}

TE_TEST_CASE(CurveSystem, RuntimeCurve_InlineAndExternalOverride)
{
    TERuntimeFloatCurve rt;
    rt.EditorCurveData.AddKey(0.0f, 1.0f);
    rt.EditorCurveData.AddKey(1.0f, 3.0f);
    TE_CHECK(fabsf(rt.Evaluate(0.5f) - 2.0f) < 0.001f);

    // Bind external shared Curve Asset — overrides inline data cleanly
    TERef<TECurveFloatAsset> ext = CreateRef<TECurveFloatAsset>();
    ext->Curve.AddKey(0.0f, 10.0f);
    ext->Curve.AddKey(1.0f, 20.0f);
    rt.ExternalCurve = ext;
    TE_CHECK(fabsf(rt.Evaluate(0.5f) - 15.0f) < 0.001f);
}

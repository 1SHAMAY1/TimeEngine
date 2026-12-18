#pragma once

#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct TestEntry
{
    TEString Category;
    TEString Name;
    bool IsStressTest = false;
    TEFunction<void(TestContext &)> Function;
};

class TE_API TestRegistry
{
public:
    static bool RegisterTest(const TEString &category, const TEString &name, bool isStress,
                             TEFunction<void(TestContext &)> func);
    static TEArray<TestEntry> &GetTests();
    static void Clear();
};

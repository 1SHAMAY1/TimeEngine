#include "PreRequisites.h"
#include "TestRegistry.hpp"

static TEArray<TestEntry> s_GlobalTestEntries;
static TEMutex s_TestRegistryMutex;

TEArray<TestEntry> &TestRegistry::GetTests() { return s_GlobalTestEntries; }

bool TestRegistry::RegisterTest(const TEString &category, const TEString &name, bool isStress,
                                TEFunction<void(TestContext &)> func)
{
    TELockGuard<TEMutex> lock(s_TestRegistryMutex);
    s_GlobalTestEntries.Add({category, name, isStress, func});
    return true;
}

void TestRegistry::Clear()
{
    TELockGuard<TEMutex> lock(s_TestRegistryMutex);
    s_GlobalTestEntries.Clear();
}

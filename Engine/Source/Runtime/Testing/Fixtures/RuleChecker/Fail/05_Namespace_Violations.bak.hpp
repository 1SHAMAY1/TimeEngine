#pragma once

namespace TE
{
class NestedInTENamespace
{
};
} // namespace TE

class TestNamespaceViolations
{
public:
    void ViolateNamespaces()
    {
        ::TE::TEScope<int> s1;
        ::TimeEngine::TERef<int> r1;
        TimeEngine::TERef<int> r2;
        TE::TEArray<int> a1;
        TE::TEMap<int, int> m1;
        TE::Move(s1);
    }
};

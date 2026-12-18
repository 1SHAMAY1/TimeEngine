#pragma once

class TestContainersViolations
{
public:
    std::vector<int> v1;
    vector<int> v2;

    std::unordered_map<int, int> m1;
    unordered_map<int, int> m2;

    std::unordered_set<int> s1;
    unordered_set<int> s2;
};

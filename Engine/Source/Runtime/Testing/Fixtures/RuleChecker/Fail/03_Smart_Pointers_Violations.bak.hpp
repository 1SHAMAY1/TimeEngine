#pragma once

class TestSmartPointersViolations
{
public:
    std::unique_ptr<int> u1;
    unique_ptr<float> u2;

    std::shared_ptr<int> s1;
    shared_ptr<float> s2;

    std::weak_ptr<int> w1;
    weak_ptr<float> w2;

    void CreatePointers()
    {
        auto u3 = std::make_unique<int>(1);
        auto u4 = make_unique<int>(2);
        auto s3 = std::make_shared<int>(3);
        auto s4 = make_shared<int>(4);
    }
};

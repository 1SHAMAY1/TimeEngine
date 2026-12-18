#pragma once

class TestStdPrefixViolations
{
public:
    void ViolateStdPrefix()
    {
        int x = 5;
        auto m = std::move(x);
        auto p = std::pair<int, int>(1, 2);
        auto t = std::tuple<int, float>(1, 2.0f);
        int mn = std::min(1, 2);
        int mx = std::max(1, 2);
        int cl = std::clamp(x, 1, 10);
        float sq = std::sqrt(4.0f);
        float sn = std::sin(1.0f);
        float cs = std::cos(1.0f);
        std::cout << "Test" << std::endl;
        std::printf("Test %d\n", x);
    }
};

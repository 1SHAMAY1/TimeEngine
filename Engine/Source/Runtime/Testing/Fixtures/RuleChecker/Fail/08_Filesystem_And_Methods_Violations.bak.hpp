#pragma once

#include <filesystem>

class TestFilesystemViolations
{
public:
    void ViolateFilesystem()
    {
        std::filesystem::path p = "test/path";
        bool ex = std::filesystem::exists(p);
        bool ex2 = filesystem::exists("test");
    }

    void ViolateLegacyMethods(TEString &str)
    {
        auto st = str.stem();
        auto fn = str.filename();
        auto pp = str.parent_path();
        bool hp = str.has_parent_path();
        auto ext = str.extension();
        str.replace_extension(".txt");
    }

    void ViolateGetline()
    {
        std::string s;
        getline(std::cin, s);
    }
};

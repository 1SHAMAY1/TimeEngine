#pragma once

#include <vector>
#include <string>
#include <map>
#include <memory>
#include <iostream>

// Violating test fixture intentionally containing banned STL and raw memory constructs
class TestViolatingEntity
{
private:
    std::string m_StdString;
    std::vector<int> m_StdVector;
    std::map<std::string, int> m_StdMap;
    std::unique_ptr<int> m_StdUniquePtr;
    std::shared_ptr<int> m_StdSharedPtr;
    char m_RawBuffer[256];

public:
    TestViolatingEntity()
    {
        int* rawPtr = new int(10);
        std::cout << *rawPtr << std::endl;
        delete rawPtr;
    }

    void DoNamespaceViolation()
    {
        TE::TEArray<int> arr;
        TE::TERef<int> r;
    }
};

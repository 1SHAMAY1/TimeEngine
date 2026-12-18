#pragma once

#include "PreRequisites.h"

// Compliant test class using 100% native TimeEngine types
class TestCompliantEntity
{
private:
    TEString m_Name;
    TEArray<int32> m_Scores;
    TEMap<TEString, int32> m_Attributes;
    TESet<uint64> m_ActiveFlags;
    TEScope<int32> m_ScopedData;
    TERef<int32> m_SharedData;

public:
    TestCompliantEntity(const TEString& name)
        : m_Name(name), m_ScopedData(CreateScope<int32>(42)), m_SharedData(CreateRef<int32>(100))
    {
        m_Scores.Add(10);
        m_Attributes.Add("Health", 100);
        m_ActiveFlags.Add(1);
    }

    TEOption<int32> GetAttribute(const TEString& key) const
    {
        if (const int32* val = m_Attributes.Find(key))
        {
            return *val;
        }
        return TENone;
    }

    void SetName(TEString&& newName)
    {
        m_Name = TEMove(newName);
    }
};

#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

// Pure table interface (decoupled from OOP Asset base).
TE_CLASS()
class TE_API TETable
{
public:
    GENERATED_BODY(TETable)

    TETable() = default;
    virtual ~TETable() = default;

    // Table Interface
    virtual size_t GetRowCount() const = 0;
    virtual TEArray<TEString> GetRowNames() const = 0;
    virtual bool ContainsRow(const TEString &rowName) const = 0;
    virtual bool RemoveRow(const TEString &rowName) = 0;
    virtual void ClearRows() = 0;

    // Import / Export
    virtual bool ExportToCSV(const TEString &csvPath) const
    {
        (void)csvPath;
        return false;
    }
    virtual bool ImportFromCSV(const TEString &csvPath)
    {
        (void)csvPath;
        return false;
    }
};

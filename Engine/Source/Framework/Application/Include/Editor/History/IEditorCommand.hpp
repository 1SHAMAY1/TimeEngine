#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class TE_API IEditorCommand
{
public:
    virtual ~IEditorCommand() = default;

    virtual void Execute() = 0;
    virtual void Undo() = 0;
    virtual void Redo() { Execute(); }

    virtual TEString GetDescription() const = 0;
    virtual bool CanMergeWith(const IEditorCommand *other) const { return false; }
    virtual void MergeWith(const IEditorCommand *other) {}
    virtual uint64_t GetTimestamp() const { return m_Timestamp; }

protected:
    uint64_t m_Timestamp = 0;
};

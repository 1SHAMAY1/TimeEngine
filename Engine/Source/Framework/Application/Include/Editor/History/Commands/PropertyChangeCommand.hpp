#pragma once
#include "Editor/History/IEditorCommand.hpp"

template <typename T>
class TE_API PropertyChangeCommand : public IEditorCommand
{
public:
    PropertyChangeCommand(const TEString &propertyName, T *targetPtr, const T &oldVal, const T &newVal,
                          TEFunction<void()> onApplied = nullptr)
        : m_PropertyName(propertyName), m_TargetPtr(targetPtr), m_OldValue(oldVal), m_NewValue(newVal),
          m_OnApplied(onApplied)
    {
    }

    void Execute() override
    {
        if (m_TargetPtr)
        {
            *m_TargetPtr = m_NewValue;
            if (m_OnApplied)
                m_OnApplied();
        }
    }

    void Undo() override
    {
        if (m_TargetPtr)
        {
            *m_TargetPtr = m_OldValue;
            if (m_OnApplied)
                m_OnApplied();
        }
    }

    TEString GetDescription() const override
    {
        return "Edit Property '" + m_PropertyName + "'";
    }

    bool CanMergeWith(const IEditorCommand *other) const override
    {
        const auto *otherCmd = DynamicCast<const PropertyChangeCommand<T> *>(other);
        if (!otherCmd)
            return false;
        return (m_TargetPtr == otherCmd->m_TargetPtr && m_PropertyName == otherCmd->m_PropertyName);
    }

    void MergeWith(const IEditorCommand *other) override
    {
        const auto *otherCmd = DynamicCast<const PropertyChangeCommand<T> *>(other);
        if (otherCmd)
        {
            m_NewValue = otherCmd->m_NewValue;
        }
    }

private:
    TEString m_PropertyName;
    T *m_TargetPtr = nullptr;
    T m_OldValue;
    T m_NewValue;
    TEFunction<void()> m_OnApplied;
};

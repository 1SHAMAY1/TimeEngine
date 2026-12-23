#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "Reflection/TETypeIds.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

/**
 * Default lightweight MVVM ViewModel base class for TimeEngine UI.
 * Uses TEInlineBitset (8B inline fast path for up to 64 fields, unbounded overflow)
 * so UI widgets update strictly on push notifications with zero polling.
 */
class TE_API TEViewModel : public TEEnableSharedFromThis<TEViewModel>
{
public:
    TEViewModel() = default;
    virtual ~TEViewModel() { TEReflectedDelegateHub::Get().ClearForInstance(this); }

    virtual TEString GetViewModelTypeName() const { return "TEViewModel"; }

    void SetFieldValue(const TEString &fieldName, const TScriptValue &value, bool notifyImmediate = true)
    {
        if (fieldName.IsEmpty())
            return;

        uint32_t *slotPtr = m_FieldSlots.Find(fieldName);
        uint32_t slot = 0;
        if (slotPtr)
        {
            slot = *slotPtr;
        }
        else
        {
            slot = static_cast<uint32_t>(m_SlotNames.Num());
            m_FieldSlots[fieldName] = slot;
            m_SlotNames.Add(fieldName);
        }

        m_FieldValues[fieldName] = value;
        if (notifyImmediate)
        {
            NotifyFieldChanged(fieldName);
        }
        else
        {
            m_DirtyFields.SetBit(slot);
        }
    }

    TScriptValue GetFieldValue(const TEString &fieldName) const
    {
        const TScriptValue *found = m_FieldValues.Find(fieldName);
        return found ? *found : TScriptValue::Nil();
    }

    bool HasField(const TEString &fieldName) const { return m_FieldValues.Find(fieldName) != nullptr; }

    TEArray<TEString> GetFieldNames() const { return m_SlotNames; }

    /**
     * Updates a field only when changed (returns true if changed).
     * When notifyImmediate is false, marks TEInlineBitset dirty until FlushNotifications().
     */
    bool UpdateField(const TEString &fieldName, const TScriptValue &value, bool notifyImmediate = true)
    {
        if (fieldName.IsEmpty())
            return false;

        if (const TScriptValue *existing = m_FieldValues.Find(fieldName))
        {
            if (existing->ToString() == value.ToString() && existing->type == value.type)
                return false;
        }
        SetFieldValue(fieldName, value, notifyImmediate);
        return true;
    }

    /**
     * Listen to changes on a single field. Returns a handle usable with Unlisten().
     */
    uint64_t Listen(const TEString &fieldName, TEFunction<void(const TScriptValue &)> callback)
    {
        if (fieldName.IsEmpty() || !callback)
            return 0;
        TEWeakRef<TEViewModel> weakSelf = shared_from_this();
        return TEReflectedDelegateHub::Get().Bind(
            this, "OnFieldChanged",
            [weakSelf, fieldName, cb = TEMove(callback)](TESpan<const TScriptValue> args)
            {
                if (args.size() > 0 && args[0].ToString() != fieldName)
                    return;
                if (auto self = weakSelf.lock())
                    cb(self->GetFieldValue(fieldName));
            });
    }

    /**
     * Listen to ALL field changes on this ViewModel. Callback receives (fieldName, newValue).
     */
    uint64_t ListenAll(TEFunction<void(const TEString &, const TScriptValue &)> callback)
    {
        if (!callback)
            return 0;
        TEWeakRef<TEViewModel> weakSelf = shared_from_this();
        return TEReflectedDelegateHub::Get().Bind(this, "OnFieldChanged",
                                                  [weakSelf, cb = TEMove(callback)](TESpan<const TScriptValue> args)
                                                  {
                                                      if (auto self = weakSelf.lock())
                                                      {
                                                          if (args.size() > 0)
                                                          {
                                                              TEString fName = args[0].ToString();
                                                              cb(fName, self->GetFieldValue(fName));
                                                          }
                                                          else
                                                          {
                                                              for (size_t i = 0; i < self->m_SlotNames.Num(); ++i)
                                                                  cb(self->m_SlotNames[i],
                                                                     self->GetFieldValue(self->m_SlotNames[i]));
                                                          }
                                                      }
                                                  });
    }

    void Unlisten(uint64_t handle)
    {
        if (handle != 0)
            TEReflectedDelegateHub::Get().Unbind(handle);
    }

    void BroadcastFieldChanged(const TEString &fieldName) { NotifyFieldChanged(fieldName); }

    void BroadcastAll()
    {
        for (size_t i = 0; i < m_SlotNames.Num(); ++i)
            NotifyFieldChanged(m_SlotNames[i]);
    }

    void NotifyFieldChanged(uint32_t fieldIndex)
    {
        if (fieldIndex < m_SlotNames.Num())
        {
            NotifyFieldChanged(m_SlotNames[fieldIndex]);
        }
    }

    void NotifyFieldChanged(const TEString &fieldName)
    {
        if (const uint32_t *slotPtr = m_FieldSlots.Find(fieldName))
            m_DirtyFields.ClearBit(*slotPtr);
        TScriptValue arg = TScriptValue::String(fieldName);
        TESpan<const TScriptValue> args(&arg, 1);
        TEReflectedDelegateHub::Get().Broadcast(this, "OnFieldChanged", args);
    }

    void FlushNotifications()
    {
        if (!m_DirtyFields.IsAnySet())
            return;
        for (uint32_t i = 0; i < static_cast<uint32_t>(m_SlotNames.Num()); ++i)
        {
            if (m_DirtyFields.TestBit(i))
            {
                m_DirtyFields.ClearBit(i);
                TScriptValue arg = TScriptValue::String(m_SlotNames[i]);
                TESpan<const TScriptValue> args(&arg, 1);
                TEReflectedDelegateHub::Get().Broadcast(this, "OnFieldChanged", args);
            }
        }
    }

    bool HasDirtyFields() const { return m_DirtyFields.IsAnySet(); }

    void ClearFields()
    {
        m_FieldValues.Clear();
        m_FieldSlots.Clear();
        m_SlotNames.Clear();
        m_DirtyFields.InlineWord = 0;
        m_DirtyFields.ExtraWords.Clear();
    }

private:
    TEInlineBitset m_DirtyFields;
    TEArray<TEString> m_SlotNames;
    TEMap<TEString, uint32_t> m_FieldSlots;
    TEMap<TEString, TScriptValue> m_FieldValues;
};

/**
 * Lightweight ViewModel subclass registry so UIAsset and gameplay code can
 * instantiate any registered TEViewModel by type name.
 */
class TE_API TEViewModelRegistry
{
public:
    using FactoryFn = TEFunction<TERef<TEViewModel>()>;

    static TEViewModelRegistry &Get()
    {
        static TEViewModelRegistry s_Instance;
        return s_Instance;
    }

    void Register(const TEString &typeName, FactoryFn factory)
    {
        if (!typeName.IsEmpty() && factory)
            m_Factories[typeName] = TEMove(factory);
    }

    TERef<TEViewModel> Create(const TEString &typeName) const
    {
        if (const FactoryFn *fn = m_Factories.Find(typeName))
            return (*fn)();
        return nullptr;
    }

    TEArray<TEString> GetRegisteredTypes() const
    {
        TEArray<TEString> out;
        for (const auto &[k, _] : m_Factories)
            out.Add(k);
        out.Sort([](const TEString &a, const TEString &b) { return a < b; });
        return out;
    }

private:
    TEViewModelRegistry()
    {
        Register("TEViewModel", []() { return CreateRef<TEViewModel>(); });
    }
    TEMap<TEString, FactoryFn> m_Factories;
};

#define TE_REGISTER_VIEWMODEL(Type)                                                                                    \
    inline static bool s_##Type##_VMReg = []()                                                                         \
    {                                                                                                                  \
        TEViewModelRegistry::Get().Register(#Type, []() -> TERef<TEViewModel> { return CreateRef<Type>(); });          \
        return true;                                                                                                   \
    }();

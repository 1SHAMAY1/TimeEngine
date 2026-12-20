#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

struct InventoryItemSlot
{
    TEString ItemID;
    int32_t Quantity = 0;
    int32_t MaxStack = 99;
};

class TE_API InventoryComponent : public TComponent
{
public:
    GENERATED_BODY(InventoryComponent)

    T_PROPERTY(int, MaxSlots, "Max Slots", 24)

    TEArray<InventoryItemSlot> Slots;

    InventoryComponent() = default;
    virtual ~InventoryComponent() override = default;

    bool AddItem(const TEString &itemID, int32_t amount = 1, int32_t maxStack = 99)
    {
        if (itemID.IsEmpty() || amount <= 0)
            return false;

        int32_t remaining = amount;

        // First stack into existing matching slots
        for (size_t i = 0; i < Slots.Num() && remaining > 0; ++i)
        {
            if (Slots[i].ItemID == itemID && Slots[i].Quantity < Slots[i].MaxStack)
            {
                int32_t space = Slots[i].MaxStack - Slots[i].Quantity;
                int32_t take = (remaining < space) ? remaining : space;
                Slots[i].Quantity += take;
                remaining -= take;
            }
        }

        // Then open new slots up to MaxSlots
        while (remaining > 0 && static_cast<int>(Slots.Num()) < MaxSlots)
        {
            int32_t take = (remaining < maxStack) ? remaining : maxStack;
            InventoryItemSlot slot;
            slot.ItemID = itemID;
            slot.Quantity = take;
            slot.MaxStack = maxStack;
            Slots.Add(slot);
            remaining -= take;
        }

        return remaining == 0;
    }

    bool RemoveItem(const TEString &itemID, int32_t amount = 1)
    {
        if (itemID.IsEmpty() || amount <= 0 || GetItemCount(itemID) < amount)
            return false;

        int32_t remaining = amount;
        for (size_t i = Slots.Num(); i > 0 && remaining > 0; --i)
        {
            size_t idx = i - 1;
            if (Slots[idx].ItemID != itemID)
                continue;

            int32_t take = (remaining < Slots[idx].Quantity) ? remaining : Slots[idx].Quantity;
            Slots[idx].Quantity -= take;
            remaining -= take;
            if (Slots[idx].Quantity <= 0)
            {
                Slots.RemoveAt(idx);
            }
        }
        return true;
    }

    int32_t GetItemCount(const TEString &itemID) const
    {
        int32_t total = 0;
        for (size_t i = 0; i < Slots.Num(); ++i)
        {
            if (Slots[i].ItemID == itemID)
                total += Slots[i].Quantity;
        }
        return total;
    }

    bool HasItem(const TEString &itemID, int32_t minAmount = 1) const
    {
        return GetItemCount(itemID) >= minAmount;
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(InventoryComponent, "Inventory Component")
T_REGISTER_PROPERTY(InventoryComponent, int, MaxSlots, "Max Slots")
T_REGISTER_PRESET(InventoryComponent, "Inventory", "RPG",
                  [](EntityID id, EntityManager *em) { em->AddComponent<InventoryComponent>(id); })
#endif

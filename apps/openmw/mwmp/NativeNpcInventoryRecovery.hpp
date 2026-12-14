#pragma once
#include "NativeNpcInventoryEvidence.hpp"
#include "PlayerCellCapture.hpp"
#include <stdexcept>
#include <algorithm>

namespace mwmp
{
    // Operate on the loaded authority actor only. Never copy a ContainerStore:
    // OpenMW registers item Ptrs in WorldModel and a shallow replacement would
    // invalidate references. Reconcile native quantities and equipment instead.
    inline bool applyNativeNpcInventoryRecovery(const MWWorld::Ptr& ptr, const PlayerCell& cell,
        const NpcState& actor, const NpcInventoryRecoveryOffer& offer, bool generated = false)
    {
        if (ptr.isEmpty() || !ptr.isInCell() || captureCell(*ptr.getCell()->getCell()) != cell
            || !ptr.getRefData().isEnabled() || !ptr.getClass().getScript(ptr).empty()
            || ptr.getRefData().getLuaScripts()) return false;
        const auto before = captureNpcInventoryEvidence(ptr, cell, actor, generated);
        if (!before || *before != offer.expected) return false;
        const auto plan = planNpcInventoryRecovery(*before, offer.target, generated);
        if (!plan || !npcInventoryRecoveryWithoutGrants(*plan)) return false;
        if (plan->delta.empty() && !plan->equipmentChanged) return true;
        auto& store = ptr.getClass().getContainerStore(ptr);
        if (store.getContListener() || !store.isResolved()) return false;
        auto* inv = ptr.getClass().hasInventoryStore(ptr) ? &ptr.getClass().getInventoryStore(ptr) : nullptr;
        if (inv && inv->getSelectedEnchantItem() != inv->end()) return false;

        // Validate both the target and the rollback state before any mutation.
        const auto preflight = [&](const NpcInventoryEvidence& desired) {
            for (const auto& [key, count] : desired.contents.items)
                if (!preflightNativeStack(key)) return false;
            const auto& esm = *MWBase::Environment::get().getESMStore();
            std::set<std::string> stackedEquipment;
            for (int slot = 0; slot < static_cast<int>(npcEquipmentSlots); ++slot)
            {
                const auto& key = desired.equipment[slot];
                if (key.empty()) continue;
                const auto instance = decodeItemInstance(key);
                if (!inv || !instance) return false;
                MWWorld::ManualRef item(esm, ESM::RefId::stringRefId(instance->base), 1);
                const auto slots = item.getPtr().getClass().getEquipmentSlots(item.getPtr());
                if (std::find(slots.first.begin(), slots.first.end(), slot) == slots.first.end()
                    || (slots.second && !stackedEquipment.insert(key).second)) return false;
            }
            return true;
        };
        if (!preflight(*before) || !preflight(offer.target)) return false;

        const auto reconcile = [&](const NpcInventoryEvidence& desired) {
            const auto observed = captureNpcInventoryEvidence(ptr, cell, actor, generated);
            if (!observed) return false;
            const auto delta = planNpcInventoryRecovery(*observed, desired, generated);
            if (!delta) return false;
            if (delta->delta.empty() && !delta->equipmentChanged) return true;
            if (inv) inv->unequipAll();
            for (const auto& [key, count] : delta->delta)
            {
                if (count < 0)
                {
                    if (removeNativeStack(store, key, -count) != -count) return false;
                }
                else if (!addNativeStack(store, key, count)) return false; // rollback only
            }
            if (inv)
            {
                for (int slot = 0; slot < static_cast<int>(npcEquipmentSlots); ++slot)
                {
                    const auto& key = desired.equipment[slot];
                    if (key.empty()) continue;
                    auto item = inv->begin();
                    while (item != inv->end() && (nativeStackKey(*item) != key || inv->isEquipped(*item))) ++item;
                    if (item == inv->end()) return false;
                    inv->equip(slot, item);
                }
            }
            const auto after = captureNpcInventoryEvidence(ptr, cell, actor, generated);
            if (!after) return false;
            const auto remaining = planNpcInventoryRecovery(*after, desired, generated);
            return remaining && remaining->delta.empty() && !remaining->equipmentChanged;
        };
        try
        {
            if (reconcile(offer.target)) return true;
        }
        catch (const std::exception&)
        {
            // Recover from the actual native state, not the planned delta.
        }
        try
        {
            if (reconcile(*before)) return false;
        }
        catch (const std::exception&)
        {
        }
        throw std::runtime_error("[MT] NPC inventory recovery rollback failed; preserve checkpoint");
    }
}

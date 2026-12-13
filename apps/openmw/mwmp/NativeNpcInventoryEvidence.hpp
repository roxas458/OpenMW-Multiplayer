#pragma once
#include "NativeContainerState.hpp"
#include <components/openmw-mp/PersistentNpcInventory.hpp>
#include <components/openmw-mp/NpcSnapshot.hpp>
#include "../mwworld/inventorystore.hpp"

namespace mwmp
{
    inline std::optional<NpcInventoryEvidence> captureNpcInventoryEvidence(const MWWorld::Ptr& ptr,
        const PlayerCell& cell, const NpcState& actor)
    {
        // Do not initialize untouched NPC custom data or resolve leveled
        // inventory. Unsupported stacks mean unknown, not an empty store.
        if (ptr.isEmpty() || !ptr.getRefData().getCustomData() || actor.contentFile < 0
            || ptr.getRefData().getMtRemotePlayer() || ptr.getRefData().isMtObjectReplica()) return std::nullopt;
        const auto& cls = ptr.getClass();
        const auto& store = cls.getContainerStore(ptr);
        if (!store.isResolved()) return std::nullopt;
        NpcInventoryEvidence v{cell, actor.contentFile, actor.reference, actor.baseId, captureContainerStore(store)};
        if (!v.contents.present) return std::nullopt;
        if (cls.hasInventoryStore(ptr))
        {
            const auto& inv = cls.getInventoryStore(ptr);
            static_assert(MWWorld::InventoryStore::Slots == npcEquipmentSlots);
            v.equipmentKnown = true;
            for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
            {
                const auto equipped = inv.getSlot(slot);
                if (equipped == inv.end()) continue;
                const auto key = nativeStackKey(*equipped);
                if (!key) return std::nullopt;
                v.equipment[slot] = *key;
            }
        }
        if (!validNpcInventoryEvidence(v)) return std::nullopt;
        return v;
    }
}

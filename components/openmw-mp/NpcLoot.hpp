#pragma once
#include <components/openmw-mp/ContainerTransfer.hpp>
#include <components/openmw-mp/PersistentNpcInventory.hpp>
#include <components/openmw-mp/NpcSnapshot.hpp>

namespace mwmp
{
    struct NpcLootPlan
    {
        NpcInventoryEvidence target;
        ContainerPlan settlement;
    };
    inline bool npcLootActorMatches(const NpcInventoryEvidence& state, const NpcState& actor)
    {
        return actor.statistics.present && actor.statistics.dead
            && npcInventoryKey(state) == NpcInventoryKey{actor.contentFile, actor.reference}
            && canonicalCellId(state.base) == canonicalCellId(actor.baseId);
    }
    // Same revision and receipt namespace as ordinary containers; the actual
    // NPC inventory stays in its own persistent map, not an ObjectState.
    inline std::optional<NpcLootPlan> planNpcLoot(const ContainerTransfer& request,
        const CellProgress& cell, const NpcInventoryEvidence& corpse, const PlayerInventory& inventory)
    {
        if (!validTransfer(request) || !npcLootOp(request.op) || !validCellProgress(cell)
            || !validNpcInventoryEvidence(corpse) || !validInventory(inventory)
            || request.cell != cell.cell || request.cell != corpse.cell
            || request.key != npcInventoryKey(corpse)
            || canonicalCellId(request.base) != canonicalCellId(corpse.base)
            || request.cellRevision != cell.revision || request.inventoryRevision != inventory.revision
            || cell.revision == std::numeric_limits<std::uint64_t>::max()
            || inventory.revision == std::numeric_limits<std::uint32_t>::max()) return std::nullopt;
        NpcLootPlan result{corpse, {corpse.contents, inventory, {}, std::nullopt}};
        auto& remaining = result.target.contents.items;
        auto& bag = result.settlement.inventory.items;
        const auto take = [&](const std::string& id, std::uint32_t count) {
            const auto found = remaining.find(id);
            if (found == remaining.end() || found->second < count) return false;
            if ((found->second -= count) == 0) remaining.erase(found);
            bag[id] += count;
            result.settlement.playerDelta.emplace_back(id, static_cast<int>(count));
            // A looted equipped stack must not remain equipped by reference.
            for (auto& equipped : result.target.equipment)
                if (equipped == id) equipped.clear();
            return true;
        };
        if (request.op == ContainerOp::NpcTakeAll)
        {
            for (const auto& [id, count] : corpse.contents.items)
                if (!take(id, count)) return std::nullopt;
        }
        else if (!take(request.item, request.count)) return std::nullopt;
        ++result.settlement.inventory.revision;
        result.settlement.contents = result.target.contents;
        if (result.settlement.playerDelta.empty() || !validNpcInventoryEvidence(result.target)
            || !validInventory(result.settlement.inventory)) return std::nullopt;
        return result;
    }
}

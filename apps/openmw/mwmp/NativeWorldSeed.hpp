#pragma once
#include "ObjectCapture.hpp"
#include "NativeNpcStatistics.hpp"
#include "NativeNpcInventoryEvidence.hpp"
#include "WorldCapture.hpp"
#include "GlobalCapture.hpp"
#include <components/openmw-mp/WorldStorage.hpp>
#include "../mwworld/worldmodel.hpp"
#include "../mwbase/environment.hpp"

namespace mwmp
{
    struct NativeWorldSeedResult
    {
        unsigned cells = 0, npcCells = 0, partial = 0, objects = 0, actors = 0, inventories = 0;
    };

    // Explicit offline export of the current native state to a fresh server
    // archive. Never merge with an existing server world or import receipts.
    inline NativeWorldSeedResult writeNativeWorldSeed(MWBase::World& world,
        MWWorld::WorldModel& model, const std::filesystem::path& output, std::string_view identity)
    {
        if (!validWorldStorageId(identity)) throw std::runtime_error("Invalid world storage ID");
        for (const auto* suffix : {"", ".bak", ".tmp", ".bak.tmp"})
            if (std::filesystem::exists(storageSibling(output, suffix)))
                throw std::runtime_error("Seed output already exists; preserve or move previous seed files first");
        const auto player = world.getPlayerPtr();
        if (player.isEmpty() || !player.isInCell()) throw std::runtime_error("Load a native save first");
        PersistentWorld state;
        const auto clock = captureWorld(world);
        if (!clock) throw std::runtime_error("Unsupported native world time");
        state.world = {1, 0, *clock};
        if (const auto globals = captureGlobals(world); globals && !globals->empty())
            state.globals = {1, 0, *globals};

        NativeWorldSeedResult result;
        std::set<NpcInventoryKey> ambiguousInventories;
        // The native CSTA reader has already populated these cell stores.
        // Never load an unvisited cell or execute a script to resolve loot.
        model.forEachLoadedCellStore([&](MWWorld::CellStore& store) {
            if (store.getState() != MWWorld::CellStore::State_Loaded || !store.hasState()) return;
            const auto cell = captureCell(*store.getCell());
            if (!validCell(cell) || cell.kind == CellKind::Unavailable)
            { ++result.partial; return; }
            if (state.cells.size() >= maxProgressCells)
                throw std::runtime_error("Too many native cells for current seed archive; no output written");
            bool objectComplete = false;
            auto objects = captureObjects(&store, objectComplete, [](const MWWorld::Ptr& ptr) {
                return ptr.getRefData().isMtObjectReplica() || ptr.getRefData().getMtRemotePlayer();
            });
            const auto oldSize = objects.size();
            std::erase_if(objects, [](const ObjectState& value) { return value.contentFile < 0; });
            for (auto& value : objects) value.activationRevision = 0;
            // Do not infer native absence or create generated references.
            const bool objectPartial = !objectComplete || oldSize != objects.size();
            ObjectBatch objectBatch{1, cell, std::move(objects), !objectPartial};
            CellProgress progress{1, cell, 1, std::move(objectBatch)};
            if (!validCellProgress(progress)) throw std::runtime_error("Invalid native object seed");
            result.objects += static_cast<unsigned>(progress.archive->objects.size());
            if (!state.cells.emplace(cell, std::move(progress)).second)
                throw std::runtime_error("Duplicate native cell identity");
            ++result.cells;

            NpcBatch actors{1, cell, {}, true};
            // Unlike live capture, no animation, physics, or AI target queries
            // against inactive cell stores. Only supported static native records.
            std::set<std::pair<std::int32_t, std::uint32_t>> seen;
            const bool visited = store.forEach([&](const MWWorld::Ptr& ptr) {
                if (ptr == player || ptr.getRefData().getMtRemotePlayer() || ptr.getRefData().isMtObjectReplica()
                    || (ptr.getType() != ESM::REC_NPC_ && ptr.getType() != ESM::REC_CREA)) return true;
                const auto ref = ptr.getCellRef().getRefNum();
                const auto base = ptr.getCellRef().getRefId();
                if (!ptr.getRefData().isEnabled() || ptr.getCellRef().getCount() <= 0
                    || !ref.hasContentFile() || !base.is<ESM::StringRefId>() || !ref.mIndex
                    || actors.actors.size() >= maxNpcStates
                    || !seen.emplace(ref.mContentFile, ref.mIndex).second)
                { actors.complete = false; return true; }
                const auto& pos = ptr.getRefData().getPosition();
                NpcState actor{ref.mContentFile, ref.mIndex, std::string(base.getRefIdString()),
                    {pos.pos[0], pos.pos[1], pos.pos[2]}, {pos.rot[0], pos.rot[1], pos.rot[2]}};
                actor.statistics = captureNpcStatistics(ptr);
                if (!actor.statistics.present || !validNpcState(actor) || !npcPositionInCell(cell, actor.position))
                { actors.complete = false; return true; }
                if (auto evidence = captureNpcInventoryEvidence(ptr, cell, actor))
                {
                    const auto key = npcInventoryKey(*evidence);
                    if (!ambiguousInventories.contains(key))
                    {
                        if (state.npcInventories.contains(key))
                        {
                            state.npcInventories.erase(key);
                            ambiguousInventories.insert(key);
                        }
                        else if (state.npcInventories.size() < maxNpcInventoryRecords)
                            state.npcInventories.emplace(key, std::move(*evidence));
                        else ++result.partial;
                    }
                }
                actors.actors.push_back(std::move(actor));
                return true;
            });
            actors.complete = actors.complete && visited;
            if (objectPartial || !actors.complete) ++result.partial;
            if (!actors.actors.empty())
            {
                if (!observePersistentNpcs(state.npcs, actors))
                    throw std::runtime_error("Invalid native NPC seed");
                ++result.npcCells;
                result.actors += static_cast<unsigned>(state.npcs.at(cell).actors.size());
            }
        });
        if (!result.cells) throw std::runtime_error("No loaded native cells with state");
        result.inventories = static_cast<unsigned>(state.npcInventories.size());
        savePersistentWorld(output, identity, state);
        return result;
    }
}

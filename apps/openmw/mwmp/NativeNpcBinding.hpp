#pragma once
#include <components/openmw-mp/RuntimeSelection.hpp>
#include "NpcCapture.hpp"
#include <components/openmw-mp/NpcBinding.hpp>

namespace mwmp
{
    // Generated references have no content-file identity. Bind only the exact
    // currently loaded RefNum and base from an accepted local publisher roster.
    template<class Visitor>
    void bindGeneratedNativeNpcs(const MWWorld::Ptr& player, MWWorld::CellStore* store,
        const NpcBatch& batch, Visitor&& visitor)
    {
        if (player.isEmpty() || !player.isInCell() || !store
            || captureCell(*store->getCell()) != batch.cell) return;
        std::map<std::uint32_t, MWWorld::Ptr> candidates;
        std::set<std::uint32_t> ambiguous;
        store->forEach([&](const MWWorld::Ptr& ptr) {
            if (ptr == player || ptr.getRefData().getMtRemotePlayer()
                || ptr.getCellRef().hasContentFile() || ptr.getCellRef().getCount() <= 0
                || !ptr.getRefData().isEnabled() || ptr.getRefData().isDeletedByContentFile()
                || (ptr.getRefData().isMtObjectReplica() && !ptr.getRefData().hasMtDynamicNpcAuthority())
                || (ptr.getType() != ESM::REC_NPC_ && ptr.getType() != ESM::REC_CREA)) return true;
            const auto ref = ptr.getCellRef().getRefNum();
            if (ref.mContentFile != -1 || !ref.mIndex) return true;
            if (std::none_of(batch.actors.begin(), batch.actors.end(), [&](const auto& actor) {
                return actor.contentFile == -1 && actor.reference == ref.mIndex;
            })) return true;
            if (!candidates.emplace(ref.mIndex, ptr).second) ambiguous.insert(ref.mIndex);
            return true;
        });
        for (const auto& actor : batch.actors)
        {
            if (actor.contentFile != -1 || ambiguous.contains(actor.reference)) continue;
            const auto found = candidates.find(actor.reference);
            if (found == candidates.end()) continue;
            const auto& ptr = found->second;
            const auto base = ptr.getCellRef().getRefId();
            if (base.is<ESM::StringRefId>() && canonicalCellId(base.getRefIdString()) == canonicalCellId(actor.baseId))
                visitor(ptr, actor);
        }
    }

    // Match to loaded native ESM3 objects only; the visitor must not retain Ptrs.
    template<class Visitor>
    NpcBindingSummary bindNativeNpcs(const MWWorld::Ptr& player, MWWorld::CellStore* store, const NpcBatch& batch, Visitor&& visitor, const NpcCellClaims* claims = nullptr)
    {
        if (player.isEmpty() || !player.isInCell() || !store) return {};
        const auto cell = captureCell(*store->getCell());
        if (cell.kind == CellKind::Unavailable || cell != batch.cell) return {};
        RequestedStaticRefs requested;
        for (const auto& actor : batch.actors)
            if (!claims || !claims->ambiguous(actor)) requested.add(actor.contentFile, actor.reference);
        NpcBindingIndex<MWWorld::Ptr> index;
        if (!requested.empty()) store->forEach([&](const MWWorld::Ptr& ptr) {
            if (ptr == player || ptr.getRefData().getMtRemotePlayer() || ptr.getRefData().isMtObjectReplica()
                || ptr.getRefData().isDeletedByContentFile() || (ptr.getType() != ESM::REC_NPC_ && ptr.getType() != ESM::REC_CREA)
                || !ptr.getRefData().isEnabled() || ptr.getCellRef().getCount() <= 0) return true;
            const auto ref = ptr.getCellRef().getRefNum();
            if (!requested.contains(ref.mContentFile, ref.mIndex)) return true;
            const auto base = ptr.getCellRef().getRefId();
            if (ref.hasContentFile() && ref.mIndex && base.is<ESM::StringRefId>())
                index.add(ref.mContentFile, ref.mIndex, base.getRefIdString(), ptr);
            return true;
        });
        return bindNpcBatch(cell, batch, index, std::forward<Visitor>(visitor), claims);
    }
}

#pragma once
#include <components/openmw-mp/NpcSnapshot.hpp>
namespace mwmp
{
    inline const NpcState* findGeneratedNpc(const NpcBatch& batch, std::uint32_t reference)
    {
        if (!validCell(batch.cell) || batch.cell.kind == CellKind::Unavailable) return nullptr;
        for (const auto& actor : batch.actors)
            if (actor.contentFile == -1 && actor.reference == reference) return &actor;
        return nullptr;
    }
    inline bool removeGeneratedReplica(const NpcBatch& batch, std::uint32_t reference, std::string_view base, bool summoned = false)
    {
        const auto* actor = findGeneratedNpc(batch, reference);
        return actor ? canonicalCellId(actor->baseId) != canonicalCellId(base) || actor->summoned != summoned : batch.complete;
    }
}

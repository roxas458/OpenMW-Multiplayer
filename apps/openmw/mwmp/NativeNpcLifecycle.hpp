#pragma once
#include "NativeNpcTransform.hpp"
#include "NativeDynamicAi.hpp"
#include <components/openmw-mp/NpcLifecycle.hpp>
#include "../mwbase/environment.hpp"
#include "../mwworld/worldmodel.hpp"
#include "../mwworld/manualref.hpp"
#include "../mwworld/esmstore.hpp"

namespace mwmp
{
    class NativeNpcLifecycle
    {
        struct Replica
        {
            ESM::RefNum local;
            std::string base;
            const MWWorld::LiveCellRefBase* identity;
            bool requiresFreshAi = false;
            bool summoned = false;
        };
        std::map<std::uint32_t, Replica> mReplicas;
        RemotePlayerId mOwner{};
        PlayerCell mCell;
        MWWorld::Ptr resolve(const Replica& replica) const
        {
            auto ptr = MWBase::Environment::get().getWorldModel()->getPtr(replica.local);
            if (ptr.isEmpty() || ptr.mRef != replica.identity || !ptr.isInCell()
                || ptr.getCellRef().getCount() <= 0 || ptr.getCellRef().hasContentFile()
                || !ptr.getRefData().isMtObjectReplica()
                || !ptr.getCellRef().getRefId().is<ESM::StringRefId>()
                || canonicalCellId(ptr.getCellRef().getRefId().getRefIdString()) != canonicalCellId(replica.base))
                return {};
            return ptr;
        }
        void remove(MWBase::World& world, const Replica& replica)
        {
            const auto ptr = resolve(replica);
            if (!ptr.isEmpty())
            {
                ptr.getRefData().revokeMtDynamicNpc();
                world.deleteObject(ptr);
            }
        }
    public:
        void clear(MWBase::World& world)
        {
            for (const auto& [id, replica] : mReplicas) remove(world, replica);
            mReplicas.clear();
            mOwner = {};
            mCell = {};
        }
        // Remove the current-cell replica registry on every location change.
        void clearOutsideCell(MWBase::World& world, const PlayerCell& cell)
        {
            if (!mReplicas.empty() && mCell != cell) clear(world);
        }
        // Only the archive registry calls this. Keep pending candidates
        // frozen; enable native AI after the exact server binding is echoed.
        template<class Session>
        void reconcileAdoptions(MWBase::World& world, Session& session, const PlayerCell& cell, bool enabled)
        {
            if (mCell != cell) return;
            using State = typename Session::DynamicNpcLocalState;
            for (auto it = mReplicas.begin(); it != mReplicas.end();)
            {
                const auto ptr = resolve(it->second);
                if (ptr.isEmpty()) { it = mReplicas.erase(it); continue; }
                const auto state = enabled && !it->second.summoned && captureCell(*ptr.getCell()->getCell()) == cell
                    ? session.dynamicNpcAdoptionState(cell, it->first, it->second.local.mIndex)
                    : State::None;
                if (state != State::None)
                {
                    // A script attached after creation makes the native object
                    // ineligible for authority; do not renew or execute its AI.
                    if (!eligibleDynamicAi(ptr))
                    {
                        ptr.getRefData().revokeMtDynamicNpc();
                        remove(world, it->second);
                        it = mReplicas.erase(it);
                        continue;
                    }
                    if (!ptr.getRefData().getMtDynamicNpcId())
                    {
                        if (const auto ai = session.takeDynamicNpcAi(cell, it->first, it->second.local.mIndex, it->second.base))
                        {
                            bool restored = false;
                            try { restored = restoreDynamicAi(ptr, *ai, session); }
                            catch (const std::exception&) {}
                            if (!restored)
                            {
                                remove(world, it->second);
                                it = mReplicas.erase(it);
                                continue;
                            }
                        }
                        else if (it->second.requiresFreshAi)
                        {
                            remove(world, it->second);
                            it = mReplicas.erase(it);
                            continue;
                        }
                        it->second.requiresFreshAi = false;
                    }
                    ptr.getRefData().renewMtDynamicNpc(it->first, state == State::Active);
                    ++it;
                }
                else if (ptr.getRefData().getMtDynamicNpcId())
                {
                    // Revoke native AI immediately. Reuse the same frozen Ptr
                    // only if the server explicitly offers this identity again
                    // in the same cell. The next grant must restore fresh AI.
                    ptr.getRefData().revokeMtDynamicNpc();
                    it->second.requiresFreshAi = true;
                    const auto* archive = enabled ? session.dynamicNpcRecovery(cell) : nullptr;
                    const auto* saved = archive && archive->complete ? findGeneratedNpc(*archive, it->first) : nullptr;
                    if (saved && captureCell(*ptr.getCell()->getCell()) == cell
                        && !saved->statistics.dead && canonicalCellId(saved->baseId) == canonicalCellId(it->second.base))
                        ++it;
                    else
                    {
                        remove(world, it->second);
                        it = mReplicas.erase(it);
                    }
                }
                else ++it;
            }
        }

        template<class Visitor>
        void update(MWBase::World& world, const MWWorld::Ptr& player, RemotePlayerId owner,
            const NpcBatch& batch, Visitor&& visitor, bool recheckConflicts = false, bool retainAdopted = false)
        {
            if (player.isEmpty() || !player.isInCell() || batch.cell.kind == CellKind::Unavailable
                || captureCell(*player.getCell()->getCell()) != batch.cell)
            {
                clear(world);
                return;
            }
            if (mOwner != owner || mCell != batch.cell)
            {
                clear(world);
                mOwner = owner;
                mCell = batch.cell;
            }
            const auto conflicts = [&](const std::string& base) {
                bool conflict = false;
                player.getCell()->forEach([&](const MWWorld::Ptr& ptr) {
                    if (ptr == player || ptr.getRefData().getMtRemotePlayer() || ptr.getCellRef().hasContentFile() || ptr.getCellRef().getCount() <= 0
                        || (ptr.getType() != ESM::REC_NPC_ && ptr.getType() != ESM::REC_CREA)
                        || !ptr.getCellRef().getRefId().is<ESM::StringRefId>()
                        || canonicalCellId(ptr.getCellRef().getRefId().getRefIdString()) != canonicalCellId(base))
                        return true;
                    for (const auto& [id, replica] : mReplicas)
                        if (replica.identity == ptr.mRef) return true;
                    conflict = true;
                    return false;
                });
                return conflict;
            };
            for (auto it = mReplicas.begin(); it != mReplicas.end();)
            {
                const auto managed = resolve(it->second);
                const bool keepAdopted = retainAdopted && !managed.isEmpty()
                    && managed.getRefData().isMtDynamicNpcPublishing()
                    && managed.getRefData().getMtDynamicNpcId() == it->first;
                if ((!keepAdopted && removeGeneratedReplica(batch, it->first, it->second.base, it->second.summoned))
                    || (recheckConflicts && conflicts(it->second.base)))
                {
                    remove(world, it->second);
                    it = mReplicas.erase(it);
                }
                else
                {
                    const auto ptr = resolve(it->second);
                    if (ptr.isEmpty()) it = mReplicas.erase(it);
                    else if (captureCell(*ptr.getCell()->getCell()) != batch.cell)
                    {
                        // An incorrectly relocated replica is not a native
                        // actor and must not be updated in another cell.
                        remove(world, it->second);
                        it = mReplicas.erase(it);
                    }
                    else ++it;
                }
            }
            for (const auto& actor : batch.actors)
            {
                if (actor.contentFile != -1 || !npcPositionInCell(batch.cell, actor.position)) continue;
                auto it = mReplicas.find(actor.reference);
                if (it == mReplicas.end())
                {
                    if (mReplicas.size() >= maxNpcStates) continue;
                    if (conflicts(actor.baseId)) continue;
                    const auto id = ESM::RefId::stringRefId(actor.baseId);
                    if (id == ESM::RefId::stringRefId("player")) continue;
                    const auto type = world.getStore().findStatic(id);
                    if (type != ESM::REC_NPC_ && type != ESM::REC_CREA) continue;
                    MWWorld::ManualRef source(world.getStore(), id, 1);
                    if (!source.getPtr().getClass().getScript(source.getPtr()).empty()
                        || source.getPtr().getRefData().getLuaScripts()) continue;
                    ESM::Position pos{};
                    for (unsigned i = 0; i < 3; ++i)
                    {
                        pos.pos[i] = actor.position[i];
                        pos.rot[i] = actor.rotation[i];
                    }
                    source.getPtr().getRefData().setMtObjectReplica(true);
                    const auto ptr = world.placeObject(source.getPtr(), player.getCell(), pos);
                    if (ptr.isEmpty() || ptr.getCellRef().hasContentFile()) continue;
                    ptr.getRefData().setMtObjectReplica(true); // transient, never a native save record
                    if (!ptr.isInCell() || captureCell(*ptr.getCell()->getCell()) != batch.cell)
                    {
                        world.deleteObject(ptr);
                        continue;
                    }
                    MWBase::Environment::get().getWorldModel()->registerPtr(ptr);
                    it = mReplicas.emplace(actor.reference, Replica{ptr.getCellRef().getRefNum(), actor.baseId, ptr.mRef, false, actor.summoned}).first;
                }
                const auto ptr = resolve(it->second);
                if (!ptr.isEmpty()) visitor(ptr, actor);
            }
        }
        std::size_t count() const { return mReplicas.size(); }
    };
}

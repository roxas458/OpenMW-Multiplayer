#pragma once
#include <components/openmw-mp/PersistentDynamicAi.hpp>
#include <components/esm3/aisequence.hpp>
#include "../mwmechanics/aisequence.hpp"
#include "../mwmechanics/aipackage.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/ptr.hpp"
#include "../mwworld/cellstore.hpp"
#include "../mwworld/worldmodel.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"
#include "PlayerCellCapture.hpp"
#include <algorithm>

namespace mwmp
{
    inline bool eligibleDynamicAi(const MWWorld::Ptr& ptr)
    {
        return !ptr.isEmpty() && ptr.isInCell() && ptr.getClass().isActor()
            && !ptr.getCellRef().hasContentFile() && !ptr.getRefData().getMtRemotePlayer()
            && ptr.getClass().getScript(ptr).empty() && !ptr.getRefData().getLuaScripts();
    }
    // Resolve only exact, currently acknowledged native references. Do not
    // invoke getTarget(), which can fall back to a base-ID lookup.
    template<class Session>
    MWWorld::Ptr resolveDynamicAiTarget(const MWWorld::Ptr& source, Session& session,
        std::uint32_t persistentId, const std::string& base, std::optional<ESM::RefNum> exact = {})
    {
        if (source.isEmpty() || !source.isInCell() || persistentId < 2) return {};
        const auto cell = captureCell(*source.getCell()->getCell());
        const auto local = session.persistentNpcReference(cell, persistentId);
        if (!local || (exact && *exact != ESM::RefNum{*local, -1})) return {};
        const auto candidate = MWBase::Environment::get().getWorldModel()->getPtr(ESM::RefNum{*local, -1});
        if (candidate == source || !eligibleDynamicAi(candidate)
            || candidate.getCellRef().getCount() <= 0 || !candidate.getRefData().isEnabled()
            || candidate.getClass().getCreatureStats(candidate).isDead()) return {};
        const auto targetCell = captureCell(*candidate.getCell()->getCell());
        const auto id = candidate.getCellRef().getRefId();
        if (!npcCellInScope(cell, targetCell) || session.persistentNpcId(targetCell, *local) != persistentId
            || !id.is<ESM::StringRefId>() || canonicalCellId(id.getRefIdString()) != canonicalCellId(base)) return {};
        return candidate;
    }

    // A render-only avatar is not a native AI target. Only an exact,
    // registered native remote actor with a fresh matching session snapshot
    // can be resolved. No actor is spawned here.
    template<class Session>
    MWWorld::Ptr resolveDynamicPlayerTarget(const MWWorld::Ptr& source, Session& session,
        RemotePlayerId playerId, std::optional<ESM::RefNum> exact = {})
    {
        if (source.isEmpty() || !source.isInCell() || !playerId) return {};
        const auto cell = captureCell(*source.getCell()->getCell());
        const auto living = [&](const MWWorld::Ptr& ptr) {
            return !ptr.isEmpty() && ptr.isInCell() && ptr.getClass().isActor()
                && ptr.getCellRef().getCount() > 0 && ptr.getRefData().isEnabled()
                && !ptr.getClass().getCreatureStats(ptr).isDead()
                && ptr.getCellRef().getRefNum().isSet()
                && (!exact || ptr.getCellRef().getRefNum() == *exact)
                && npcCellInScope(cell, captureCell(*ptr.getCell()->getCell()));
        };
        if (session.isLocalPlayer(playerId))
        {
            const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
            return living(player) ? player : MWWorld::Ptr{};
        }
        const auto& snapshots = session.remoteSnapshots();
        const auto snapshot = snapshots.find(playerId);
        if (snapshot == snapshots.end() || !session.isRemotePlayerFresh(playerId)
            || !npcCellInScope(cell, snapshot->second.cell)) return {};
        const auto& stats = session.remoteStatistics();
        const auto stat = stats.find(playerId);
        if (stat != stats.end() && stat->second.values.dead) return {};
        const auto model = MWBase::Environment::get().getWorldModel();
        MWWorld::Ptr result;
        for (const auto& [ref, ptr] : model->getPtrRegistryView())
        {
            if (ptr.isEmpty() || ptr.getRefData().getMtRemotePlayer() != playerId
                || ptr.getCellRef().hasContentFile() || ptr.getRefData().getLuaScripts()
                || !ptr.getClass().getScript(ptr).empty() || !living(ptr) || captureCell(*ptr.getCell()->getCell()) != snapshot->second.cell) continue;
            if (!result.isEmpty()) return {};
            result = ptr;
        }
        return result;
    }

    template<class Session>
    std::optional<DynamicAiSequence> captureDynamicAi(const MWWorld::Ptr& ptr, Session& session)
    {
        if (!eligibleDynamicAi(ptr)) return std::nullopt;
        const auto& sequence = ptr.getClass().getCreatureStats(ptr).getAiSequence();
        // Reject unrepresentable packages before serialization, including
        // packages whose native writeState intentionally writes nothing.
        std::size_t count = 0;
        for (const auto& p : sequence)
        {
            const auto type = p->getTypeId();
            if (++count > maxDynamicAiPackages || (type != MWMechanics::AiPackageTypeId::Wander
                && type != MWMechanics::AiPackageTypeId::Travel && type != MWMechanics::AiPackageTypeId::Follow
                && type != MWMechanics::AiPackageTypeId::Escort
                && type != MWMechanics::AiPackageTypeId::Activate)) return std::nullopt;
        }
        ESM::AiSequence::AiSequence native;
        sequence.writeState(native);
        if (native.mPackages.size() != count) return std::nullopt;
        DynamicAiSequence result;
        const auto cell = captureCell(*ptr.getCell()->getCell());
        const auto captureTarget = [&](DynamicAiPackage& p, const ESM::RefNum& ref, const ESM::RefId& base) {
            if (ref.mContentFile != -1 || !ref.mIndex || !base.is<ESM::StringRefId>()) return false;
            const auto target = MWBase::Environment::get().getWorldModel()->getPtr(ref);
            if (target.isEmpty() || !target.isInCell()) return false;
            const auto targetCell = captureCell(*target.getCell()->getCell());
            if (!npcCellInScope(cell, targetCell)) return false;
            const auto id = session.persistentNpcId(targetCell, ref.mIndex);
            if (!id) return false;
            p.targetId = *id; p.targetBase = base.getRefIdString();
            return !resolveDynamicAiTarget(ptr, session, p.targetId, p.targetBase, ref).isEmpty();
        };
        for (const auto& entry : native.mPackages)
        {
            DynamicAiPackage p;
            if (entry.mType == ESM::AiSequence::Ai_Wander)
            {
                const auto& w = static_cast<const ESM::AiSequence::AiWander&>(*entry.mPackage);
                p.kind = DynamicAiKind::Wander;
                p.repeat = w.mData.mShouldRepeat != 0;
                p.initialPosition = w.mStoredInitialActorPosition;
                if (p.initialPosition)
                    std::copy_n(w.mInitialActorPosition.mValues, 3, p.position.begin());
                p.distance = w.mData.mDistance; p.duration = w.mData.mDuration;
                p.timeOfDay = w.mData.mTimeOfDay; p.remaining = w.mDurationData.mRemainingDuration;
                std::copy_n(w.mData.mIdle, 8, p.idle.begin());
            }
            else if (entry.mType == ESM::AiSequence::Ai_Travel)
            {
                const auto& t = static_cast<const ESM::AiSequence::AiTravel&>(*entry.mPackage);
                if (t.mHidden) return std::nullopt;
                p.kind = DynamicAiKind::Travel; p.repeat = t.mRepeat;
                p.position = {t.mData.mX, t.mData.mY, t.mData.mZ};
            }
            else if (entry.mType == ESM::AiSequence::Ai_Follow)
            {
                const auto& t = static_cast<const ESM::AiSequence::AiFollow&>(*entry.mPackage);
                if (t.mCommanded) return std::nullopt; // native command/summon effects are not transferable
                const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                const auto nativeTarget = t.mTargetActor.isSet()
                    ? MWBase::Environment::get().getWorldModel()->getPtr(t.mTargetActor) : MWWorld::Ptr{};
                const auto playerId = !player.isEmpty() && t.mTargetActor.isSet()
                    && t.mTargetActor == player.getCellRef().getRefNum()
                    ? session.localPlayerId() : (nativeTarget.isEmpty() ? RemotePlayerId{} : nativeTarget.getRefData().getMtRemotePlayer());
                if (playerId)
                {
                    if (resolveDynamicPlayerTarget(ptr, session, playerId, t.mTargetActor).isEmpty()) return std::nullopt;
                    p.kind = DynamicAiKind::FollowPlayer; p.playerTarget = playerId;
                    p.targetBase = "player"; // canonical network target, not a local base ID
                }
                else
                {
                    if (!captureTarget(p, t.mTargetActor, t.mTargetId)) return std::nullopt;
                    p.kind = DynamicAiKind::Follow;
                }
                p.repeat = t.mRepeat;
                p.position = {t.mData.mX, t.mData.mY, t.mData.mZ}; p.duration = t.mData.mDuration;
                p.remaining = t.mRemainingDuration; p.destinationCell = t.mCellId;
                p.alwaysFollow = t.mAlwaysFollow; p.active = t.mActive;
            }
            else if (entry.mType == ESM::AiSequence::Ai_Escort)
            {
                const auto& t = static_cast<const ESM::AiSequence::AiEscort&>(*entry.mPackage);
                if (!captureTarget(p, t.mTargetActor, t.mTargetId)) return std::nullopt;
                p.kind = DynamicAiKind::Escort; p.repeat = t.mRepeat;
                p.position = {t.mData.mX, t.mData.mY, t.mData.mZ}; p.duration = t.mData.mDuration;
                p.remaining = t.mRemainingDuration; p.destinationCell = t.mCellId;
            }
            else if (entry.mType == ESM::AiSequence::Ai_Activate)
            {
                const auto& t = static_cast<const ESM::AiSequence::AiActivate&>(*entry.mPackage);
                if (!t.mTargetId.is<ESM::StringRefId>()) return std::nullopt;
                p.kind = DynamicAiKind::ActivateIntent;
                p.targetBase = t.mTargetId.getRefIdString(); p.repeat = t.mRepeat;
            }
            else return std::nullopt;
            result.push_back(p);
        }
        if (!validDynamicAiSequence(result)) return std::nullopt;
        return result;
    }

    // Only the frozen managed replica may receive archive AI; never mutate
    // native saved actors or Lua/script-owned actors. Rebuild pathfinding
    // from the native package instead of trusting a peer's path nodes.
    template<class Session>
    bool restoreDynamicAi(const MWWorld::Ptr& ptr, const DynamicAiSequence& packages, Session& session)
    {
        if (!eligibleDynamicAi(ptr) || !ptr.getRefData().isMtObjectReplica()
            || ptr.getRefData().hasMtDynamicNpcAuthority() || !validDynamicAiSequence(packages)
            || !executableDynamicAi(packages)) return false;
        ESM::AiSequence::AiSequence native;
        for (const auto& p : packages)
        {
            ESM::AiSequence::AiPackageContainer entry;
            if (p.kind == DynamicAiKind::Wander)
            {
                auto w = std::make_unique<ESM::AiSequence::AiWander>();
                w->mData.mDistance = p.distance; w->mData.mDuration = p.duration;
                w->mData.mTimeOfDay = p.timeOfDay; w->mData.mShouldRepeat = p.repeat;
                std::copy(p.idle.begin(), p.idle.end(), w->mData.mIdle);
                w->mDurationData.mRemainingDuration = p.remaining;
                w->mStoredInitialActorPosition = p.initialPosition;
                std::copy(p.position.begin(), p.position.end(), w->mInitialActorPosition.mValues);
                entry.mType = ESM::AiSequence::Ai_Wander; entry.mPackage = std::move(w);
            }
            else if (p.kind == DynamicAiKind::Travel)
            {
                auto t = std::make_unique<ESM::AiSequence::AiTravel>();
                t->mData = {p.position[0], p.position[1], p.position[2]};
                t->mHidden = false; t->mRepeat = p.repeat;
                entry.mType = ESM::AiSequence::Ai_Travel; entry.mPackage = std::move(t);
            }
            else
            {
                const MWWorld::Ptr target = playerDynamicAi(p)
                    ? resolveDynamicPlayerTarget(ptr, session, p.playerTarget)
                    : resolveDynamicAiTarget(ptr, session, p.targetId, p.targetBase);
                if (target.isEmpty() || !target.isInCell()) return false;
                const auto ref = target.getCellRef().getRefNum();
                const auto base = target.getCellRef().getRefId();
                if (p.kind == DynamicAiKind::Follow || playerDynamicAi(p))
                {
                    auto t = std::make_unique<ESM::AiSequence::AiFollow>();
                    t->mData = {p.position[0], p.position[1], p.position[2], p.duration};
                    t->mTargetActor = ref; t->mTargetId = base; t->mCellId = p.destinationCell;
                    t->mRemainingDuration = p.remaining; t->mRepeat = p.repeat;
                    t->mAlwaysFollow = p.alwaysFollow; t->mActive = p.active; t->mCommanded = false;
                    entry.mType = ESM::AiSequence::Ai_Follow; entry.mPackage = std::move(t);
                }
                else
                {
                    auto t = std::make_unique<ESM::AiSequence::AiEscort>();
                    t->mData = {p.position[0], p.position[1], p.position[2], p.duration};
                    t->mTargetActor = ref; t->mTargetId = base; t->mCellId = p.destinationCell;
                    t->mRemainingDuration = p.remaining; t->mRepeat = p.repeat;
                    entry.mType = ESM::AiSequence::Ai_Escort; entry.mPackage = std::move(t);
                }
            }
            native.mPackages.push_back(std::move(entry));
        }
        MWMechanics::AiSequence replacement;
        replacement.readState(native);
        auto& current = ptr.getClass().getCreatureStats(ptr).getAiSequence();
        const MWMechanics::AiSequence previous(current);
        try
        {
            current = replacement;
            if (captureDynamicAi(ptr, session) == std::optional<DynamicAiSequence>{packages}) return true;
        }
        catch (...)
        {
            current = previous;
            throw;
        }
        current = previous;
        return false;
    }
}

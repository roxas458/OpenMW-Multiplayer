#pragma once
#include <components/openmw-mp/PersistentDynamicAi.hpp>
#include <components/esm3/aisequence.hpp>
#include "../mwmechanics/aisequence.hpp"
#include "../mwmechanics/aipackage.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/ptr.hpp"
#include <algorithm>

namespace mwmp
{
    inline bool eligibleDynamicAi(const MWWorld::Ptr& ptr)
    {
        return !ptr.isEmpty() && ptr.isInCell() && ptr.getClass().isActor()
            && !ptr.getCellRef().hasContentFile() && !ptr.getRefData().getMtRemotePlayer()
            && ptr.getClass().getScript(ptr).empty() && !ptr.getRefData().getLuaScripts();
    }
    inline std::optional<DynamicAiSequence> captureDynamicAi(const MWWorld::Ptr& ptr)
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
                && type != MWMechanics::AiPackageTypeId::Travel)) return std::nullopt;
        }
        ESM::AiSequence::AiSequence native;
        sequence.writeState(native);
        if (native.mPackages.size() != count) return std::nullopt;
        DynamicAiSequence result;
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
            else return std::nullopt;
            result.push_back(p);
        }
        if (!validDynamicAiSequence(result)) return std::nullopt;
        return result;
    }

    // Only the frozen managed replica may receive archive AI; never mutate
    // native saved actors or Lua/script-owned actors. Rebuild pathfinding
    // from the native package instead of trusting a peer's path nodes.
    inline bool restoreDynamicAi(const MWWorld::Ptr& ptr, const DynamicAiSequence& packages)
    {
        if (!eligibleDynamicAi(ptr) || !ptr.getRefData().isMtObjectReplica()
            || ptr.getRefData().hasMtDynamicNpcAuthority() || !validDynamicAiSequence(packages)) return false;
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
            else
            {
                auto t = std::make_unique<ESM::AiSequence::AiTravel>();
                t->mData = {p.position[0], p.position[1], p.position[2]};
                t->mHidden = false; t->mRepeat = p.repeat;
                entry.mType = ESM::AiSequence::Ai_Travel; entry.mPackage = std::move(t);
            }
            native.mPackages.push_back(std::move(entry));
        }
        MWMechanics::AiSequence replacement;
        replacement.readState(native);
        auto& current = ptr.getClass().getCreatureStats(ptr).getAiSequence();
        current = replacement;
        return captureDynamicAi(ptr) == std::optional<DynamicAiSequence>{packages};
    }
}

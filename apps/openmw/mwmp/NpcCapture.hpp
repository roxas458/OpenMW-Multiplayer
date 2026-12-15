#pragma once
#include "PlayerCellCapture.hpp"
#include "PlayerMotionCapture.hpp"
#include "NativeNpcStatistics.hpp"
#include "NativeNpcCombat.hpp"
#include <components/openmw-mp/PersistentDynamicNpcs.hpp>
#include <components/openmw-mp/NpcTransform.hpp>
#include "../mwbase/world.hpp"
#include "../mwworld/refdata.hpp"
#include "../mwworld/class.hpp"
#include <set>
#include <map>
#include <iterator>
#include <tuple>
#include "../mwmechanics/aipackage.hpp"

namespace mwmp
{
    // Capture loaded ESM3 actors and eligible generated actors in loaded cells.
    inline std::vector<NpcState> captureNpcs(MWBase::World& world, const MWWorld::Ptr& player, MWWorld::CellStore* store, bool& complete, RemotePlayerId localId = 0, DynamicNpcSavedHints* hints = nullptr)
    {
        complete = false;
        if (hints) hints->clear();
        std::vector<NpcState> actors;
        if (player.isEmpty() || !player.isInCell() || !store) return actors;
        using Key = std::tuple<bool, std::int32_t, std::uint32_t>;
        std::map<Key, MWWorld::Ptr> candidates;
        std::set<Key> seen;
        std::map<std::pair<std::string, std::uint32_t>, unsigned> savedIdentityCounts;
        // Track identities independently of the bounded candidate selection.
        // Eviction from candidates must not erase evidence of a duplicate.
        constexpr std::size_t maxScannedIdentities = 4096;
        bool invalidRoster = false;
        const auto& esm = world.getStore();
        bool truncated = false;
        const auto cell = captureCell(*store->getCell());
        const auto playerCell = captureCell(*player.getCell()->getCell());
        std::set<ESM::RefNum> summoned;
        const auto collectSummons = [&](const MWWorld::Ptr& caster) {
            if (caster.isEmpty() || !caster.getClass().isActor() || caster.getRefData().getMtRemotePlayer()
                || caster.getRefData().isMtObjectReplica() || caster.getRefData().isDeletedByContentFile()
                || !caster.getRefData().isEnabled() || caster.getCellRef().getCount() <= 0) return;
            for (const auto& [effect, ref] : caster.getClass().getCreatureStats(caster).getSummonedCreatureMap())
                if (ref.isSet() && !ref.hasContentFile()) summoned.insert(ref);
        };
        collectSummons(player);
        // Scan loaded casters before the bounded roster selection; no base-ID heuristics.
        store->forEach([&](const MWWorld::Ptr& ptr) { collectSummons(ptr); return true; });
        const bool visited = store->forEach([&](const MWWorld::Ptr& ptr) {
            if (ptr == player || ptr.getRefData().getMtRemotePlayer() || (ptr.getRefData().isMtObjectReplica()
                    && (!ptr.getRefData().isMtDynamicNpcPublishing() || cell != playerCell))
                || (ptr.getType() != ESM::REC_NPC_ && ptr.getType() != ESM::REC_CREA)
                || ptr.getRefData().isDeletedByContentFile()
                || !ptr.getRefData().isEnabled() || ptr.getCellRef().getCount() <= 0) return true;
            const auto ref = ptr.getCellRef().getRefNum();
            const auto id = ptr.getCellRef().getRefId();
            if (!ref.mIndex || !id.is<ESM::StringRefId>()) { truncated = true; return true; }
            if (!ref.hasContentFile() && (ref.mContentFile != -1
                || !ptr.getClass().getScript(ptr).empty() || ptr.getRefData().getLuaScripts()
                || esm.findStatic(id) != ptr.getType()))
            {
                // Unsupported generated actors still belong to this cell. Do not
                // advertise a complete roster or allow an idle-cell handoff over them.
                truncated = true;
                return true;
            }
            const auto base = id.getRefIdString();
            if (base.empty() || base.size() > 128 || ref.mContentFile < -1 || ref.mContentFile >= 1000)
            { truncated = true; return true; }
            const Key key{!ref.hasContentFile(), ref.mContentFile, ref.mIndex};
            if (!seen.insert(key).second)
            {
                candidates.erase(key);
                truncated = true;
                return true;
            }
            if (seen.size() > maxScannedIdentities) { invalidRoster = true; return false; }
            // Count all scanned eligible save identities before the bounded roster truncation.
            if (hints && !ref.hasContentFile() && !summoned.contains(ref) && !ptr.getRefData().isMtObjectReplica())
            {
                const auto& saved = ptr.getRefData().getMtPersistentNpcIdentity();
                if (saved.valid()) ++savedIdentityCounts[{saved.world, saved.id}];
            }
            candidates.emplace(key, ptr);
            if (candidates.size() > maxNpcStates)
            {
                candidates.erase(std::prev(candidates.end()));
                truncated = true;
            }
            return true;
        });
        if (invalidRoster) return actors;
        // Only capture expensive native state for the bounded deterministic selection.
        for (const auto& [key, ptr] : candidates)
        {
            const auto ref = ptr.getCellRef().getRefNum();
            const auto id = ptr.getCellRef().getRefId();
            const auto base = id.getRefIdString();
            const auto& pos = ptr.getRefData().getPosition();
            const auto* animation = world.getAnimation(ptr);
            const auto motion = captureMotion(animation);
            NpcState actor{ref.mContentFile, ref.mIndex, std::string(base),
                {pos.pos[0], pos.pos[1], pos.pos[2]}, {pos.rot[0], pos.rot[1], pos.rot[2]},
                motion.group, motion.speed, captureNpcStatistics(ptr), captureNpcCombat(ptr, animation)};
            const auto& ai = ptr.getClass().getCreatureStats(ptr).getAiSequence();
            actor.companion = ai.hasPackage(MWMechanics::AiPackageTypeId::Follow) || ai.hasPackage(MWMechanics::AiPackageTypeId::Escort);
            actor.summoned = summoned.contains(ref);
            actor.grounded = groundMotion(actor.motion) && !actor.statistics.dead && world.isOnGround(ptr)
                && !world.isSwimming(ptr) && !world.isFlying(ptr);
            // Only observe the current native AI package. Never infer a
            // target from proximity or execute an AI action from a snapshot.
            if (actor.combat.engaged && actor.statistics.present && !actor.statistics.dead)
            {
                MWWorld::Ptr target;
                if (ptr.getClass().getCreatureStats(ptr).getAiSequence().getCombatTarget(target)
                    && target == player && target.isInCell()
                    && npcCellInScope(cell, captureCell(*target.getCell()->getCell())))
                    actor.targetPlayer = localId;
            }
            if (!validNpcState(actor) || !npcPositionInCell(cell, actor.position))
            {
                truncated = true;
                continue;
            }
            if (hints && durableGeneratedNpc(actor) && !ptr.getRefData().isMtObjectReplica())
            {
                const auto& saved = ptr.getRefData().getMtPersistentNpcIdentity();
                if (saved.valid() && actor.statistics.present)
                    hints->emplace(actor.reference, DynamicNpcSavedHint{saved.id, saved.world});
            }
            actors.push_back(std::move(actor));
        }
        std::sort(actors.begin(), actors.end(), [](const auto& a, const auto& b) {
            return std::tie(a.contentFile, a.reference) < std::tie(b.contentFile, b.reference);
        });
        // Duplicate save identities are ambiguous. Remove all their
        // candidates from this publication rather than picking an arbitrary one.
        if (hints)
        {
            // Counts include eligible actors outside the selected 96 entries.
            std::set<std::uint32_t> ambiguous;
            for (const auto& [ref, hint] : *hints)
                if (savedIdentityCounts.at({hint.world, hint.id}) > 1) ambiguous.insert(ref);
            if (!ambiguous.empty())
            {
                truncated = true;
                std::erase_if(actors, [&](const auto& actor) {
                    return actor.contentFile == -1 && ambiguous.contains(actor.reference);
                });
                for (auto ref : ambiguous) hints->erase(ref);
            }
        }
        complete = visited && !truncated;
        return actors;
    }
}

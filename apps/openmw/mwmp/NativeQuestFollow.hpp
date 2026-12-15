#pragma once
#include "ClientSession.hpp"
#include "NativeQuestStage.hpp"
#include "QuestRewardCapture.hpp"
#include <set>

namespace mwmp
{
    // Local consent is scoped to one loaded character and network session.
    // The existing reward generation also changes on synchronous save loads,
    // where the engine may never see a frame outside State_Running.
    class NativeQuestFollow
    {
        std::set<std::string> mIds;
        std::set<std::string> mFinishIds;
        std::uint64_t mCharacter = 0;
        std::uint64_t mSession = 0;

    public:
        std::set<std::string>& ids(const ClientSession& session)
        {
            if (mCharacter != rewardCaptureGeneration || mSession != session.sessionGeneration()
                || !session.isConnected() || !rewardCaptureEnabled)
            {
                mIds.clear();
                mFinishIds.clear();
                mCharacter = rewardCaptureGeneration;
                mSession = session.sessionGeneration();
            }
            return mIds;
        }

        void allowFinish(const ClientSession& session, const std::string& id, bool enabled)
        {
            ids(session);
            if (enabled && mIds.contains(id)) mFinishIds.insert(id);
            else mFinishIds.erase(id);
        }
        void clearFinish() { mFinishIds.clear(); }

        // At most one native mutation per journal tick. The next one must
        // wait for the local journal to round-trip through the server.
        std::optional<QuestStageApply> update(const ClientSession& session, MWBase::Journal& journal,
            const JournalValues& local)
        {
            if (ids(session).empty() || !session.worldReplayReady() || session.pendingTransfer()
                || !session.acknowledgedJournal().revision
                || session.acknowledgedJournal().values != local) return std::nullopt;
            for (const auto& id : mIds)
            {
                const auto authority = session.questAuthority().entries.find(id);
                if (authority == session.questAuthority().entries.end()) continue;
                const auto& entry = authority->second;
                if (entry.status != QuestAuthorityStatus::Active || entry.rewardObserved
                    || (entry.finished && !mFinishIds.contains(id))) continue;
                // A stale remote presence cannot advance the local quest even
                // if the last journal and authority records remain cached.
                if (!session.isRemotePlayerFresh(entry.owner)) continue;
                const auto remote = session.remoteJournals().find(entry.owner);
                if (remote == session.remoteJournals().end()
                    || !session.authorizesQuestStage(entry.owner, remote->second, entry.stage, entry.finished)) continue;
                const auto& values = remote->second.values;
                const auto transition = followQuestTransition(local, values, entry.stage, mFinishIds.contains(id));
                if (!transition) continue;
                const auto next = prepareNativeQuestStage(journal, local, values, id, *transition);
                if (!next || *next != entry.stage) continue;
                const auto current = local.quests.find(id);
                const auto result = applyNativeQuestStage(journal, values, id,
                    current == local.quests.end() ? 0 : current->second.index, next->index, *transition);
                if (result != QuestStageApply::Applied) { mIds.clear(); mFinishIds.clear(); }
                return result;
            }
            return std::nullopt;
        }
    };
}

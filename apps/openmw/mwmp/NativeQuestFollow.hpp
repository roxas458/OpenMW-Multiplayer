#pragma once
#include "ClientSession.hpp"
#include "NativeQuestStage.hpp"
#include "QuestRewardCapture.hpp"
#include <set>
#include <fstream>
#include <filesystem>
#include <components/openmw-mp/QuestFollowPolicy.hpp>
#include <components/openmw-mp/PartyJournalView.hpp>

namespace mwmp
{
    // Local consent is scoped to one loaded character and network session.
    // The existing reward generation also changes on synchronous save loads,
    // where the engine may never see a frame outside State_Running.
    class NativeQuestFollow
    {
        std::set<std::string> mIds;
        std::set<std::string> mFinishIds;
        std::set<std::string> mExcludedIds;
        QuestFollowMode mMode = QuestFollowMode::Off;
        std::uint64_t mCharacter = 0;
        std::uint64_t mSession = 0, mParty = 0;
        bool mPreferProgress = false;
        std::filesystem::path mPreference;

    public:
        std::set<std::string>& ids(const ClientSession& session)
        {
            if (mCharacter != rewardCaptureGeneration || mSession != session.sessionGeneration()
                || mParty != session.party().id || !session.isConnected() || !rewardCaptureEnabled)
            {
                mIds.clear();
                mFinishIds.clear();
                mExcludedIds.clear();
                mParty = session.party().id;
                mMode = mParty && session.isConnected() && rewardCaptureEnabled && mPreferProgress ? QuestFollowMode::Progress : QuestFollowMode::Off;
                mCharacter = rewardCaptureGeneration;
                mSession = session.sessionGeneration();
            }
            return mIds;
        }

        void loadPreference(const std::filesystem::path& path)
        {
            mPreference = path;
            std::ifstream in(path);
            int value = 0;
            if (in >> value && (value == 0 || value == 1)) mPreferProgress = value == 1;
        }
        bool setPreferredMode(const ClientSession& session, QuestFollowMode mode)
        {
            setMode(session, mode);
            mPreferProgress = mode != QuestFollowMode::Off;
            // Do not remember permission to auto-complete quests across characters.
            if (mPreference.empty()) return false;
            const auto temp = std::filesystem::path(mPreference).concat(".tmp");
            try
            {
                std::ofstream out(temp, std::ios::trunc);
                out << (mPreferProgress ? 1 : 0) << '\n';
                out.flush(); out.close();
                if (!out) return false;
                std::filesystem::rename(temp, mPreference);
                return true;
            }
            catch (const std::exception&) { return false; }
        }
        QuestFollowMode mode(const ClientSession& session) { ids(session); return mMode; }
        void setMode(const ClientSession& session, QuestFollowMode mode)
        {
            ids(session);
            mIds.clear(); mFinishIds.clear(); mExcludedIds.clear();
            mMode = mode;
        }
        void exclude(const ClientSession& session, const std::string& id)
        {
            ids(session);
            mIds.erase(id); mFinishIds.erase(id);
            if (mMode != QuestFollowMode::Off) mExcludedIds.insert(id);
        }

        void allowFinish(const ClientSession& session, const std::string& id, bool enabled)
        {
            ids(session);
            if (mIds.contains(id)) mExcludedIds.erase(id);
            if (enabled && mIds.contains(id)) mFinishIds.insert(id);
            else mFinishIds.erase(id);
        }
        void clearFinish() { mFinishIds.clear(); }
        bool following(const ClientSession& session, const std::string& id, bool finished)
        {
            ids(session);
            return !mExcludedIds.contains(id) && (mIds.contains(id) || automaticQuestSelected(mMode, finished));
        }
        void allowProgress(const ClientSession& session, const std::string& id)
        {
            ids(session);
            mExcludedIds.erase(id); mIds.insert(id);
        }

        // At most one native mutation per journal tick. The next one must
        // wait for the local journal to round-trip through the server.
        std::optional<QuestStageApply> update(const ClientSession& session, MWBase::Journal& journal,
            const JournalValues& local)
        {
            ids(session);
            if (!session.partyReady() || !session.party().id || (mIds.empty() && mMode == QuestFollowMode::Off) || !session.worldReplayReady() || session.pendingTransfer()
                || !session.acknowledgedJournal().revision
                || session.acknowledgedJournal().values != local) return std::nullopt;
            if (session.acknowledgedDialogue().values.active || partyDialogueBlocksFollow(session.party(), session.localPlayerId(),
                    session.remoteDialogues(), [&](auto id) { return session.isDialogueFresh(id); })) return std::nullopt;
            auto candidates = mIds;
            for (const auto& [id, entry] : session.party().quests.entries)
                if (automaticQuestSelected(mMode, entry.finished) && !mExcludedIds.contains(id)) candidates.insert(id);
            for (const auto& id : candidates)
            {
                const auto authority = session.party().quests.entries.find(id);
                if (authority == session.party().quests.entries.end()) continue;
                const auto& entry = authority->second;
                const bool finishAllowed = mFinishIds.contains(id) || automaticQuestSelected(mMode, true);
                if (entry.status != QuestAuthorityStatus::Active || entry.rewardObserved
                    || (entry.finished && !finishAllowed)) continue;
                // A stale remote presence cannot advance the local quest even
                // if the last journal and authority records remain cached.
                if (!session.isRemotePlayerFresh(entry.owner)) continue;
                const auto remote = session.remoteJournals().find(entry.owner);
                if (remote == session.remoteJournals().end()
                    || !session.authorizesPartyQuestStage(entry.owner, remote->second, entry.stage, entry.finished)) continue;
                const auto& values = remote->second.values;
                const auto transition = followQuestTransition(local, values, entry.stage, finishAllowed);
                if (!transition) continue;
                const auto next = prepareNativeQuestStage(journal, local, values, id, *transition);
                if (!next || *next != entry.stage) continue;
                const auto current = local.quests.find(id);
                const auto result = applyNativeQuestStage(journal, values, id,
                    current == local.quests.end() ? 0 : current->second.index, next->index, *transition);
                if (result != QuestStageApply::Applied) setMode(session, QuestFollowMode::Off);
                return result;
            }
            return std::nullopt;
        }
    };
}

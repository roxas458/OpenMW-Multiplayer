#pragma once
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/DialogueSession.hpp>
#include <components/openmw-mp/QuestStageSync.hpp>

namespace mwmp
{
    // Presentation only. Never infer quest locations or add discovered topics to another character.
    enum class PartyJournalRelation { Unknown, NotStarted, Behind, Matched, Ahead, Divergent };
    inline PartyJournalRelation comparePartyJournal(const JournalValues& local,
        const JournalValues& remote, const std::string& id)
    {
        if (!local.complete || !remote.complete || !local.historyComplete || !remote.historyComplete
            || !validJournal({1, local}) || !validJournal({1, remote})) return PartyJournalRelation::Unknown;
        const auto theirs = questAuthorityPath(remote, id);
        if (!theirs) return PartyJournalRelation::Unknown;
        if (!local.quests.contains(id))
        {
            for (const auto& entry : local.history) if (entry.quest == id) return PartyJournalRelation::Unknown;
            return PartyJournalRelation::NotStarted;
        }
        const auto ours = questAuthorityPath(local, id);
        if (!ours) return PartyJournalRelation::Unknown;
        const bool prefix = authorityPrefix(*ours, *theirs), reverse = authorityPrefix(*theirs, *ours);
        if (prefix && reverse) return PartyJournalRelation::Matched;
        if (prefix) return PartyJournalRelation::Behind;
        if (reverse) return PartyJournalRelation::Ahead;
        return PartyJournalRelation::Divergent;
    }
    inline std::set<std::string> additionalPartyTopics(const JournalValues& local, const JournalValues& remote)
    {
        std::set<std::string> result;
        if (!validJournal({1, local}) || !validJournal({1, remote})) return result;
        for (const auto& topic : remote.topics)
            if (!local.topics.contains(topic)) result.insert(topic);
        return result;
    }
    // Last observed unfinished journal entry, not a selected objective or
    // an inferred map destination. Partial snapshots never manufacture a goal.
    inline std::optional<JournalRecord> latestUnfinishedPartyQuest(const JournalValues& journal)
    {
        if (!validJournal({1, journal}) || !journal.complete || !journal.historyComplete) return {};
        for (auto it = journal.history.rbegin(); it != journal.history.rend(); ++it)
        {
            const auto q = journal.quests.find(it->quest);
            if (q != journal.quests.end() && !q->second.finished && q->second.index == it->index)
                return *it;
        }
        return {};
    }
    // A native conversation may still execute a result script after the first
    // observed journal change. Never apply a peer's stage during a fresh opening.
    inline bool partyDialogueBlocksFollow(const PartyState& party, RemotePlayerId local,
        const std::map<RemotePlayerId, DialogueSession>& dialogues, const auto& fresh)
    {
        for (const auto& [id, dialogue] : dialogues)
            if (partyAllows(party, local, id) && fresh(id) && dialogue.values.active) return true;
        return false;
    }
    inline bool observedDialogueChanged(const DialogueValues& before, const DialogueValues& after)
    {
        return after.active && (!sameDialogueActor(before, after) || before.topicId != after.topicId
            || before.choices.selection != after.choices.selection
            || before.choices.awaiting != after.choices.awaiting || before.choices.offered != after.choices.offered);
    }
}

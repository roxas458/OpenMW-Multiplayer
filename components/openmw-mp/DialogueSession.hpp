#pragma once
#include <components/openmw-mp/PlayerJournal.hpp>
#include <components/openmw-mp/PlayerCell.hpp>
#include <chrono>
#include <map>
#include <optional>

namespace mwmp
{
    inline constexpr unsigned maxDialogueChoices = 32;
    struct DialogueChoiceState
    {
        bool awaiting = false;
        bool complete = true;
        std::vector<std::int32_t> offered;
        std::uint32_t selection = 0;
        std::int32_t selected = 0;
        bool operator==(const DialogueChoiceState&) const = default;
    };
    inline bool validDialogueChoices(const DialogueChoiceState& c)
    {
        if ((!c.selection && c.selected != 0) || c.offered.size() > maxDialogueChoices) return false;
        if (!c.awaiting && (!c.offered.empty() || !c.complete)) return false;
        if (!c.complete && c.offered.size() != maxDialogueChoices) return false;
        return std::set<std::int32_t>(c.offered.begin(), c.offered.end()).size() == c.offered.size();
    }
    inline constexpr std::size_t maxDialogueNameBytes = 128, maxDialogueChoiceBytes = 256,
        maxDialogueResponseBytes = 2048;

    // Whole UTF-8 code points only; no embedded control bytes or NULs.
    inline std::string boundedDialogueText(std::string_view input, std::size_t limit)
    {
        std::string out;
        for (std::size_t i = 0; i < input.size() && out.size() < limit;)
        {
            const auto c = static_cast<unsigned char>(input[i]);
            const unsigned n = c < 0x80 ? 1 : c >= 0xc2 && c <= 0xdf ? 2
                : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
            if (!n || i + n > input.size() || out.size() + n > limit) break;
            bool valid = true;
            for (unsigned j = 1; j < n; ++j)
                valid &= (static_cast<unsigned char>(input[i + j]) & 0xc0) == 0x80;
            if (n >= 3)
            {
                const auto second = static_cast<unsigned char>(input[i + 1]);
                if ((c == 0xe0 && second < 0xa0) || (c == 0xed && second >= 0xa0)
                    || (c == 0xf0 && second < 0x90) || (c == 0xf4 && second >= 0x90)) valid = false;
            }
            if (!valid) break;
            if (n == 1 && ((c < 32 && c != '\n' && c != '\t') || c == 127)) out += ' ';
            else out.append(input.substr(i, n));
            i += n;
        }
        return out;
    }

    struct DialoguePreview
    {
        std::string actor, choice, response;
        bool operator==(const DialoguePreview&) const = default;
    };
    inline bool validDialoguePreview(const DialoguePreview& p)
    {
        return boundedDialogueText(p.actor, maxDialogueNameBytes) == p.actor
            && boundedDialogueText(p.choice, maxDialogueChoiceBytes) == p.choice
            && boundedDialogueText(p.response, maxDialogueResponseBytes) == p.response;
    }
    inline DialoguePreview dialoguePreviewForRecipient(const DialoguePreview& p, bool senderOrPartyMember)
    { return senderOrPartyMember ? p : DialoguePreview{}; }

    struct DialogueValues
    {
        bool active = false;
        PlayerCell cell;
        std::int32_t contentFile = -1;
        std::uint32_t reference = 0;
        std::string baseId;
        // Last observed topic of this conversation, not a remote script command.
        std::string topicId;
        DialogueChoiceState choices;
        DialoguePreview preview;
        bool operator==(const DialogueValues&) const = default;
    };
    // A placed reference keeps its identity across cell moves. Record names and
    // actor positions supplied by peers cannot create a second writer.
    inline bool sameDialogueReference(const DialogueValues& a, const DialogueValues& b)
    {
        return a.active && b.active && a.contentFile == b.contentFile && a.reference == b.reference;
    }
    inline bool sameDialogueActor(const DialogueValues& a, const DialogueValues& b)
    {
        return sameDialogueReference(a, b) && a.cell == b.cell
            && canonicalCellId(a.baseId) == canonicalCellId(b.baseId);
    }
    struct DialogueSession
    {
        std::uint32_t revision = 0;
        DialogueValues values;
    };
    // Local presentation history, never persisted or used as quest evidence.
    inline constexpr std::size_t maxPartyDialogueHistory = 32;
    struct PartyDialogueLine
    {
        std::uint64_t player = 0;
        std::string name;
        DialogueValues values;
    };
    class PartyDialogueHistory
    {
        std::vector<PartyDialogueLine> mLines;
        std::map<std::uint64_t, DialogueValues> mLast;
    public:
        void clear() { mLines.clear(); mLast.clear(); }
        void forget(std::uint64_t id) { mLast.erase(id); }
        const std::vector<PartyDialogueLine>& lines() const { return mLines; }
        void observe(std::uint64_t id, const std::string& name, const DialogueValues& value, bool allowed)
        {
            if (!id || !allowed || !value.active) { forget(id); return; }
            if (value.preview.response.empty() || !validDialoguePreview(value.preview)) return;
            const auto prior = mLast.find(id);
            if (prior != mLast.end() && sameDialogueActor(prior->second, value)
                && prior->second.topicId == value.topicId && prior->second.choices.selection == value.choices.selection
                && prior->second.preview == value.preview) return;
            mLast.insert_or_assign(id, value);
            mLines.push_back({id, name, value});
            if (mLines.size() > maxPartyDialogueHistory) mLines.erase(mLines.begin());
        }
    };

    // The existing native cooperative window uses one list item per line.
    // Split on complete UTF-8 code points, preferring word boundaries; do not
    // silently discard any part of an already bounded response.
    inline std::string wrapDialogueHistory(std::string_view input, std::size_t columns = 46)
    {
        if (!columns) return std::string(input);
        std::string result;
        std::size_t start = 0;
        while (start < input.size())
        {
            std::size_t end = start, count = 0, space = std::string_view::npos;
            while (end < input.size() && count < columns && input[end] != '\n')
            {
                if (input[end] == ' ') space = end;
                ++end;
                while (end < input.size() && (static_cast<unsigned char>(input[end]) & 0xc0) == 0x80) ++end;
                ++count;
            }
            if (end < input.size() && input[end] != '\n' && space != std::string_view::npos && space > start)
                end = space + 1;
            result.append(input.substr(start, end - start));
            if (end == input.size()) break;
            result += '\n';
            start = end + (input[end] == '\n' ? 1 : 0);
        }
        return result;
    }

    inline constexpr auto dialogueHeartbeat = std::chrono::seconds(1);
    inline constexpr auto dialogueTimeout = std::chrono::seconds(5);
    inline constexpr auto dialogueOpeningTimeout = std::chrono::seconds(4);
    inline bool dialogueFresh(std::chrono::steady_clock::time_point received, std::chrono::steady_clock::time_point now)
    { return received != std::chrono::steady_clock::time_point{} && now >= received && now - received < dialogueTimeout; }
    // The ordered reliable transport can deliver an earlier acknowledgement
    // after a newer heartbeat was submitted. Retain the exact submission time
    // and values for a bounded set of in-flight revisions.
    class DialogueRequests
    {
        using Clock = std::chrono::steady_clock;
        struct Request { DialogueValues values; Clock::time_point sent; };
        std::map<std::uint32_t, Request> mRequests;
    public:
        void clear() { mRequests.clear(); }
        void remember(const DialogueSession& request, Clock::time_point now)
        {
            std::erase_if(mRequests, [&](const auto& entry) { return !dialogueFresh(entry.second.sent, now); });
            mRequests.insert_or_assign(request.revision, Request{request.values, now});
            while (mRequests.size() > 16) mRequests.erase(mRequests.begin());
        }
        std::optional<Clock::time_point> acknowledge(const DialogueSession& reply, std::uint32_t accepted,
            Clock::time_point now)
        {
            const auto request = mRequests.find(reply.revision);
            if (reply.revision <= accepted || request == mRequests.end()
                || (reply.values.active && reply.values != request->second.values)
                || !dialogueFresh(request->second.sent, now)) return {};
            const auto sent = request->second.sent;
            mRequests.erase(mRequests.begin(), mRequests.upper_bound(reply.revision));
            return sent;
        }
    };
    inline bool validDialogueSession(const DialogueSession& value)
    {
        if (!value.revision) return false;
        const auto& d = value.values;
        if (!d.active) return d == DialogueValues{};
        return validCell(d.cell) && d.cell.kind != CellKind::Unavailable
            && d.contentFile >= 0 && d.contentFile < 1000 && d.reference && validJournalId(d.baseId)
            && (d.topicId.empty() || validJournalId(d.topicId)) && validDialogueChoices(d.choices)
            && validDialoguePreview(d.preview);
    }
}

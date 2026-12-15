#pragma once
#include "ClientSession.hpp"
#include "CoopLocale.hpp"
#include <components/openmw-mp/PartyHudModel.hpp>
#include <components/openmw-mp/PartyJournalView.hpp>
#include <MyGUI_TextIterator.h>

namespace mwmp
{
    inline std::string capturePartyDialogue(const ClientSession& session, const PartyHudOptions& options)
    {
        if ((!options.dialogue && !options.questGoals) || !session.partyReady() || !session.worldReplayReady() || !session.party().id) return {};
        std::string text;
        unsigned shown = 0;
        for (auto id : session.party().members)
        {
            if (!options.dialogue || session.isLocalPlayer(id) || !session.isDialogueFresh(id)) continue;
            const auto person = session.roster().find(id);
            const auto dialogue = session.remoteDialogues().find(id);
            if (person == session.roster().end() || dialogue == session.remoteDialogues().end()
                || !dialogue->second.values.active) continue;
            const auto& preview = dialogue->second.values.preview;
            if (preview.actor.empty() && preview.choice.empty() && preview.response.empty()) continue;
            if (shown++) text += "\n\n";
            text += person->second.name + " — " + (preview.actor.empty() ? dialogue->second.values.baseId : preview.actor);
            if (!preview.choice.empty()) text += "\n" + std::string(coopText("Choice: ", "Выбор: ")) + preview.choice;
            if (!preview.response.empty())
            {
                const auto excerpt = boundedDialogueText(preview.response, 640);
                text += "\n" + excerpt;
                if (excerpt.size() < preview.response.size())
                    text += coopText("… [F6: dialogue history]", "… [F6: история диалогов]");
            }
            if (shown == 2) break;
        }
        if (options.questGoals && text.empty())
        {
            unsigned goals = 0;
            for (auto id : session.party().members)
            {
                if (session.isLocalPlayer(id) || !session.isJournalFresh(id)) continue;
                const auto person = session.roster().find(id);
                const auto journal = session.remoteJournals().find(id);
                if (person == session.roster().end() || journal == session.remoteJournals().end()) continue;
                const auto latest = latestUnfinishedPartyQuest(journal->second.values);
                if (!latest) continue;
                if (!goals++) text = coopText("Recent unfinished quests", "Последние незавершённые задания");
                text += "\n" + person->second.name + ": " + latest->quest + " (" + std::to_string(latest->index) + ")";
                if (goals == 3) break;
            }
        }
        return text;
    }

    inline std::vector<PartyHudRow> capturePartyHud(const ClientSession& session, const PlayerCell& local,
        const std::array<float, 3>& position, const PartyHudOptions& options)
    {
        std::vector<PartyHudRow> rows;
        if (!session.partyReady() || !session.worldReplayReady() || !session.party().id) return rows;
        const auto& group = session.party();
        for (auto id : group.members)
        {
            if (session.isLocalPlayer(id)) continue;
            const auto person = session.roster().find(id);
            if (person == session.roster().end()) continue;
            PartyHudRow row;
            row.label = person->second.name;
            if (session.isRemotePlayerFresh(id))
            {
                const auto snapshot = session.remoteSnapshots().find(id);
                if (snapshot != session.remoteSnapshots().end())
                {
                    row.cell = snapshot->second.cell;
                    row.position = snapshot->second.position;
                    row.hasPosition = validCell(row.cell) && row.cell.kind != CellKind::Unavailable
                        && std::all_of(row.position.begin(), row.position.end(), [](float v) { return std::isfinite(v) && std::abs(v) <= 1e8f; });
                    if (options.distance)
                    {
                        const auto distance = partyDistance(local, position, row.cell, row.position);
                        row.label += distance ? " · " + std::to_string(static_cast<unsigned>(*distance)) + coopText(" u", " ед.")
                            : coopText(" · other area", " · другая область");
                    }
                    if (options.direction && samePartySpace(local, row.cell))
                        if (const auto dir = partyDirection(position, row.position))
                        {
                            const std::array<const char*, 8> names{coopText("N", "С"), coopText("NE", "СВ"), coopText("E", "В"), coopText("SE", "ЮВ"), coopText("S", "Ю"), coopText("SW", "ЮЗ"), coopText("W", "З"), coopText("NW", "СЗ")};
                            row.label += std::string(" · ") + names[*dir];
                        }
                }
                const auto stats = session.remoteStatistics().find(id);
                if (stats != session.remoteStatistics().end())
                {
                    row.hasStats = true;
                    for (unsigned i = 0; i < 3; ++i) row.bars[i] = partyBar(stats->second.values.dynamics[i]);
                    if (stats->second.values.dead) row.label += coopText(" [dead]", " [мёртв]");
                }
                // Statistics are last-known values, not authoritative health predictions.
                if (row.hasStats) row.label += "*";
                const auto dialogue = session.remoteDialogues().find(id);
                if (dialogue != session.remoteDialogues().end() && session.isDialogueFresh(id) && dialogue->second.values.active)
                    row.label += coopText(" [talking]", " [диалог]");
            }
            else row.label += coopText(" [waiting]", " [ожидание]");
            rows.push_back(std::move(row));
        }
        for (const auto& [id, name] : group.offline)
        {
            PartyHudRow row;
            row.label = name + coopText(" [offline]", " [не в сети]");
            rows.push_back(std::move(row));
        }
        // Keep the selected goal at the top of the HUD, and all points on the maps.
        for (const auto& [id, point] : group.waypoints.points)
        {
            PartyHudRow row;
            row.waypoint = true; row.activeGoal = group.waypoints.active == id;
            row.cell = point.cell; row.position = point.position; row.hasPosition = true;
            row.category = point.category;
            row.label = std::string(coopText("Goal ", "Цель ")) + waypointLabel(id, point);
            if (options.distance)
            {
                const auto distance = waypointDistance(local, position, point);
                row.label += distance ? " · " + std::to_string(static_cast<unsigned>(*distance)) + coopText(" u", " ед.")
                    : coopText(" · other area", " · другая область");
            }
            if (options.direction && samePartySpace(local, row.cell))
                if (const auto dir = partyDirection(position, row.position))
                {
                    const std::array<const char*, 8> names{coopText("N", "С"), coopText("NE", "СВ"), coopText("E", "В"), coopText("SE", "ЮВ"), coopText("S", "Ю"), coopText("SW", "ЮЗ"), coopText("W", "З"), coopText("NW", "СЗ")};
                    row.label += std::string(" · ") + names[*dir];
                }
            rows.push_back(std::move(row));
        }
        return rows;
    }
}

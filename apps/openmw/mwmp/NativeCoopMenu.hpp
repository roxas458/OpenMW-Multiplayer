#pragma once
#include "CoopMenuInput.hpp"
#include "NativeQuestFollow.hpp"
#include "../mwgui/windowmanagerimp.hpp"
#include <algorithm>
#include <vector>

namespace mwmp
{
    // Native modal pages, not an independent MyGUI tab layout yet.
    class NativeCoopMenu
    {
        enum class Page { Closed, Home, Players, Quests, World, Settings, Invite };
        Page mPage = Page::Closed;
        std::uint64_t mSession = 0, mGame = 0, mParty = 0;
        RemotePlayerId mTarget = 0;
        std::size_t mInviteIndex = 0;
        std::string name(const ClientSession& session, RemotePlayerId id) const
        {
            const auto person = session.roster().find(id);
            return person == session.roster().end() ? std::string("Player") : person->second.name;
        }
        void open(Page page, ClientSession& session, MWGui::WindowManager& ui, NativeQuestFollow& follow, std::uint64_t game)
        {
            if (ui.isGuiMode() || ui.isConsoleMode() || ui.isInteractiveMessageBoxActive()) return;
            const auto& group = session.party();
            std::string text = "OpenMW Multiplayer\n";
            std::vector<std::string> buttons{"Back"};
            mTarget = 0;
            switch (page)
            {
                case Page::Home:
                    text += "Cooperative menu\n" + std::string(group.id ? "In a party" : "Playing solo");
                    text += "\nServer ping: " + (session.serverPing() < 0 ? std::string("unknown") : std::to_string(session.serverPing()) + " ms");
                    buttons = {"Close", "Players", "Quests", "World", "Settings"};
                    break;
                case Page::Players:
                    text += "Players / Party\n";
                    { unsigned count = 0;
                      for (const auto& [id, player] : session.roster())
                      {
                          if (count++ == 8) { text += "\nMore players connected."; break; }
                          text += "\n" + player.name + (session.isLocalPlayer(id) ? " (you)" : "")
                              + (group.members.contains(id) ? " [party]" : "") + (group.leader == id ? " [leader]" : "");
                      }
                    }
                    if (!session.partyReady()) text += "\nWaiting for server confirmation.";
                    else if (!group.id)
                    {
                        if (group.invitation)
                        {
                            mTarget = group.invitation;
                            text += "\nInvitation from " + name(session, mTarget);
                            buttons = {"Back", "Accept", "Decline"};
                        }
                        else buttons = {"Back", "Create party"};
                    }
                    else if (session.isLocalPlayer(group.leader)) buttons = {"Back", "Invite player", "Disband"};
                    else buttons = {"Back", "Leave party"};
                    break;
                case Page::Invite:
                    { std::vector<RemotePlayerId> eligible;
                      for (const auto& [id, player] : session.roster())
                          if (!session.isLocalPlayer(id) && !group.members.contains(id) && session.isRemotePlayerFresh(id)) eligible.push_back(id);
                      text += "Invite a player";
                      if (!eligible.empty() && session.isLocalPlayer(group.leader))
                      {
                          mInviteIndex %= eligible.size();
                          mTarget = eligible[mInviteIndex];
                          text += "\n" + name(session, mTarget) + " (" + std::to_string(mInviteIndex + 1) + "/" + std::to_string(eligible.size()) + ")";
                          buttons = {"Back", "Invite", "Next"};
                      }
                      else text += "\nNo available players.";
                    }
                    break;
                case Page::Quests:
                    text += "Party quests";
                    if (!group.id) text += "\nJoin a party to synchronize journal entries.";
                    { unsigned count = 0;
                      for (const auto& [id, entry] : group.quests.entries)
                      {
                          if (count++ == 8) { text += "\nMore entries in the party journal."; break; }
                          text += "\n" + id + " : " + std::to_string(entry.stage.index)
                              + (entry.finished ? " (finished)" : "")
                              + (entry.status == QuestAuthorityStatus::Conflict ? " [conflict]" : entry.status == QuestAuthorityStatus::Frozen ? " [frozen]" : "")
                              + (entry.rewardObserved ? " [reward evidence]" : "");
                      }
                    }
                    break;
                case Page::World:
                    text += "Shared world\nWorld revision: " + std::to_string(session.sharedWorld().revision)
                        + "\nTracked cells: " + std::to_string(session.cellProgress().size())
                        + "\nWeather and physical world are shared across the server.";
                    break;
                case Page::Settings:
                    { const auto mode = follow.mode(session);
                      text += "Quest synchronization\n" + std::string(mode == QuestFollowMode::Off ? "Disabled"
                          : mode == QuestFollowMode::Progress ? "Progress" : "Progress and simple completion");
                      text += "\nOnly compatible party journal entries. No automatic rewards or script replay.";
                      if (group.id && session.partyReady()) buttons = {"Back", "Off", "Progress", "Include completion"};
                    }
                    break;
                default: return;
            }
            if (ui.showCoopOptions(text, buttons))
            {
                mPage = page; mSession = session.sessionGeneration(); mGame = game; mParty = group.id;
            }
        }
    public:
        void update(ClientSession* session, MWGui::WindowManager& ui, NativeQuestFollow& follow, std::uint64_t game)
        {
            const int choice = ui.readCoopOption();
            const bool request = coopMenuRequested;
            coopMenuRequested = false;
            if (!session) { mPage = Page::Closed; return; }
            if (choice >= 0)
            {
                const auto page = mPage;
                mPage = Page::Closed;
                if (mSession != session->sessionGeneration() || mGame != game || mParty != session->party().id) return;
                if (page == Page::Home)
                {
                    if (choice >= 1 && choice <= 4)
                        open(static_cast<Page>(static_cast<int>(Page::Players) + choice - 1), *session, ui, follow, game);
                }
                else if (page != Page::Closed)
                {
                    const auto& group = session->party();
                    if (choice == 0) open(Page::Home, *session, ui, follow, game);
                    else if (page == Page::Settings && group.id && session->partyReady() && choice <= 3)
                        follow.setMode(*session, static_cast<QuestFollowMode>(choice - 1));
                    else if (page == Page::Players && session->partyReady())
                    {
                        if (!group.id && group.invitation && mTarget == group.invitation)
                            session->requestParty(choice == 1 ? PartyAction::Accept : PartyAction::Decline, choice == 1 ? mTarget : 0);
                        else if (!group.id && !group.invitation && !mTarget && choice == 1) session->requestParty(PartyAction::Create);
                        else if (group.id && session->isLocalPlayer(group.leader) && choice == 1)
                        { mInviteIndex = 0; open(Page::Invite, *session, ui, follow, game); }
                        else if (group.id && ((session->isLocalPlayer(group.leader) && choice == 2)
                            || (!session->isLocalPlayer(group.leader) && choice == 1))) session->requestParty(PartyAction::Leave);
                    }
                    else if (page == Page::Invite && session->partyReady() && mTarget)
                    {
                        if (choice == 1) session->requestParty(PartyAction::Invite, mTarget);
                        else if (choice == 2) { ++mInviteIndex; open(Page::Invite, *session, ui, follow, game); }
                    }
                }
            }
            else if (request) open(Page::Home, *session, ui, follow, game);
        }
    };
}

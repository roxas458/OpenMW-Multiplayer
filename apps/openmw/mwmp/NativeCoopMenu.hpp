#pragma once
#include "CoopMenuInput.hpp"
#include "CoopLocale.hpp"
#include "NativeQuestFollow.hpp"
#include "../mwgui/windowmanagerimp.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <components/openmw-mp/PartyHudModel.hpp>
#include <components/openmw-mp/PartyJournalView.hpp>
#include <vector>

namespace mwmp
{
    // Native MyGUI window backed by session-scoped, server-validated actions.
    class NativeCoopMenu
    {
        enum class Page { Closed, Home, Players, Quests, World, Settings, Invite, Transfer, Kick, HudSettings, HudAppearance, Waypoints, WaypointSettings, JournalMembers, DialogueMembers, QuestDetail, DialogueHistory, DialogueSettings, LanguageSettings };
        Page mPage = Page::Closed;
        std::uint64_t mSession = 0, mGame = 0, mParty = 0;
        RemotePlayerId mTarget = 0, mLeader = 0, mInvitation = 0;
        RemotePlayerId mNotifiedInvitation = 0;
        bool mOfflineTarget = false;
        std::uint64_t mNotificationSession = 0, mDialogueNoticeParty = 0, mDialogueNoticeGame = 0;
        std::map<RemotePlayerId, DialogueValues> mObservedDialogues;
        bool mDialogueNoticeInitialized = false;
        std::chrono::steady_clock::time_point mNextDialogueNotice{};
        std::size_t mInviteIndex = 0, mWaypointIndex = 0, mJournalIndex = 0, mQuestIndex = 0;
        std::size_t mHistoryIndex = 0;
        std::string mSelectedQuest;
        std::uint64_t mQuestViewRevision = 0;
        std::uint64_t mWaypointTarget = 0;
        std::uint32_t mWaypointRevision = 0;
        std::uint64_t mNoticeParty = 0;
        std::uint32_t mNoticeWaypointRevision = 0;
        std::uint64_t mGoalParty = 0, mGoalId = 0, mGoalSession = 0;
        std::optional<PartyWaypoint> mLastGoal;
        bool mReachedGoal = false;
        std::map<std::string, std::pair<int, bool>> mNoticeQuestStages, mPendingQuestNotices;
        std::uint64_t mNoticeGame = 0;
        std::chrono::steady_clock::time_point mNextQuestNotice{};
        bool mQuestNoticeInitialized = false;
        std::chrono::steady_clock::time_point mRefresh{};
        PartyHudOptions mHudOptions;
        std::filesystem::path mHudPreference;
        std::string name(const ClientSession& session, RemotePlayerId id) const
        {
            const auto person = session.roster().find(id);
            return person == session.roster().end() ? std::string(coopText("Player", "Игрок")) : person->second.name;
        }
        static std::string cellLabel(const PlayerCell& cell)
        {
            if (cell.kind == CellKind::Unavailable) return coopText("Unknown location", "Место неизвестно");
            if (cell.kind == CellKind::Interior) return cell.id;
            return cell.id + " (" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ")";
        }
        static std::string dynamicLabel(const DynamicValue& value)
        {
            return std::to_string(static_cast<int>(std::round(value.current))) + "/"
                + std::to_string(static_cast<int>(std::round(std::max(0.f, value.base + value.modifier))));
        }
        void open(Page page, ClientSession& session, MWGui::WindowManager& ui, NativeQuestFollow& follow, std::uint64_t game, bool refresh = false)
        {
            if ((!refresh && ui.isGuiMode()) || ui.isConsoleMode() || ui.isInteractiveMessageBoxActive()) return;
            const auto& group = session.party();
            std::string text = "OpenMW Multiplayer\n";
            std::vector<std::string> buttons{coopText("Back", "Назад")};
            mTarget = 0; mOfflineTarget = false;
            switch (page)
            {
                case Page::Home:
                    text += std::string(coopText("Cooperative menu\n", "Меню кооператива\n")) + std::string(group.id ? coopText("In a party", "В отряде") : coopText("Playing solo", "Одиночное прохождение"));
                    text += std::string(coopText("\nServer ping: ", "\nПинг сервера: ")) + (session.serverPing() < 0 ? std::string(coopText("unknown", "неизвестно")) : std::to_string(session.serverPing()) + coopText(" ms", " мс"));
                    buttons = {coopText("Close", "Закрыть"), coopText("Players", "Игроки"), coopText("Quests", "Квесты"), coopText("World", "Мир"), coopText("Settings", "Настройки")};
                    break;
                case Page::Players:
                    text += coopText("Players / Party\n", "Игроки / Отряд\n");
                    if (group.id) text += std::string(coopText("Party #", "Отряд №")) + std::to_string(group.id) + " (" + std::to_string(group.members.size() + group.offline.size()) + "/8)";
                    {
                      for (const auto& [id, player] : session.roster())
                      {
                          text += "\n" + player.name + (session.isLocalPlayer(id) ? coopText(" (you)", " (вы)") : "")
                              + (group.members.contains(id) ? coopText(" [party]", " [отряд]") : "") + (group.leader == id ? coopText(" [leader]", " [лидер]") : "");
                          if (!group.members.contains(id) || session.isLocalPlayer(id)) continue;
                          if (!session.isRemotePlayerFresh(id))
                          { text += coopText("\n    Waiting for presence", "\n    Ожидание данных"); continue; }
                          const auto snapshot = session.remoteSnapshots().find(id);
                          if (snapshot != session.remoteSnapshots().end())
                              text += "\n    " + cellLabel(snapshot->second.cell);
                          const auto stats = session.remoteStatistics().find(id);
                          if (stats != session.remoteStatistics().end())
                          {
                              const auto& values = stats->second.values;
                              text += "\n    " + std::string(coopText("Level ", "Уровень ")) + std::to_string(values.level)
                                  + (values.dead ? coopText(" [dead]", " [мёртв]") : "");
                              text += "\n    " + std::string(coopText("HP ", "Здоровье ")) + dynamicLabel(values.dynamics[0])
                                  + coopText("   MP ", "   Магия ") + dynamicLabel(values.dynamics[1]);
                              text += "\n    " + std::string(coopText("Fatigue ", "Запас сил ")) + dynamicLabel(values.dynamics[2])
                                  + coopText(" (last known)", " (последние данные)");
                          }
                      }
                    }
                    for (const auto& [id, player] : group.offline)
                        text += "\n" + player + coopText(" [offline]", " [не в сети]");
                    if (group.id && !group.leader) text += coopText("\nLeader offline", "\nЛидер не в сети");
                    if (!session.partyReady()) text += coopText("\nWaiting for server confirmation.", "\nОжидание подтверждения сервера.");
                    else if (!group.id)
                    {
                        if (group.invitation)
                        {
                            mTarget = group.invitation;
                            text += coopText("\nInvitation from ", "\nПриглашение от ") + name(session, mTarget);
                            buttons = {coopText("Back", "Назад"), coopText("Accept", "Принять"), coopText("Decline", "Отклонить")};
                        }
                        else buttons = {coopText("Back", "Назад"), coopText("Create party", "Создать отряд")};
                    }
                    else if (session.isLocalPlayer(group.leader)) buttons = {coopText("Back", "Назад"), coopText("Invite player", "Пригласить"), coopText("Disband", "Распустить"), coopText("Transfer leadership", "Передать лидерство"), coopText("Remove member", "Исключить участника")};
                    else buttons = {coopText("Back", "Назад"), coopText("Leave party", "Покинуть отряд")};
                    break;
                case Page::Invite:
                case Page::Transfer:
                case Page::Kick:
                    { const bool transfer = page == Page::Transfer;
                      const bool kick = page == Page::Kick;
                      std::vector<std::pair<RemotePlayerId, bool>> eligible;
                      for (const auto& [id, player] : session.roster())
                          if (!session.isLocalPlayer(id) && (group.members.contains(id) == (transfer || kick)) && session.isRemotePlayerFresh(id)) eligible.emplace_back(id, false);
                      if (kick) for (const auto& [id, name] : group.offline) eligible.emplace_back(id, true);
                      text += kick ? coopText("Remove member", "Исключить участника") : transfer ? coopText("Select new leader", "Выберите нового лидера") : coopText("Invite a player", "Пригласить игрока");
                      if (!eligible.empty() && session.isLocalPlayer(group.leader))
                      {
                          mInviteIndex %= eligible.size();
                          mTarget = eligible[mInviteIndex].first; mOfflineTarget = eligible[mInviteIndex].second;
                          text += "\n" + (mOfflineTarget ? group.offline.at(mTarget) : name(session, mTarget)) + " (" + std::to_string(mInviteIndex + 1) + "/" + std::to_string(eligible.size()) + ")";
                          buttons = {coopText("Back", "Назад"), kick ? coopText("Remove", "Исключить") : transfer ? coopText("Transfer", "Передать") : coopText("Invite", "Пригласить"), coopText("Next", "Далее")};
                      }
                      else text += coopText("\nNo available players.", "\nНет доступных игроков.");
                    }
                    break;
                case Page::Quests:
                    if (group.id && session.partyReady())
                    {
                        buttons.push_back(coopText("Member journals", "Журналы игроков"));
                        buttons.push_back(coopText("Conversations", "Диалоги"));
                        buttons.push_back(coopText("Quest details", "Подробнее"));
                        buttons.push_back(coopText("Dialogue history", "История диалогов"));
                    }
                    text += coopText("Party quests", "Квесты отряда");
                    if (!group.id) text += coopText("\nJoin a party to synchronize journal entries.", "\nВступите в отряд для синхронизации журнала.");
                    {
                      for (const auto& [id, entry] : group.quests.entries)
                      {
                          text += "\n" + id + coopText(" — stage ", " — стадия ") + std::to_string(entry.stage.index)
                              + (entry.finished ? coopText(" (finished)", " (завершено)") : "")
                              + (entry.status == QuestAuthorityStatus::Conflict ? coopText(" [conflict]", " [конфликт]") : entry.status == QuestAuthorityStatus::Frozen ? coopText(" [frozen]", " [ожидание]") : "")
                              + (entry.rewardObserved ? coopText(" [reward evidence]", " [сведения о награде]") : "");
                      }
                    }
                    break;
                case Page::DialogueHistory:
                {
                    text += coopText("Party dialogue history (this session)", "История диалогов отряда (эта сессия)");
                    const auto& lines = session.partyDialogueHistory().lines();
                    if (!group.id || !session.partyReady() || lines.empty())
                    { text += coopText("\nNo received replies yet.", "\nПока нет полученных реплик."); break; }
                    mHistoryIndex = std::min(mHistoryIndex, lines.size() - 1);
                    const auto& line = lines[lines.size() - 1 - mHistoryIndex];
                    const auto& d = line.values;
                    text += "\n" + std::to_string(lines.size() - mHistoryIndex) + "/" + std::to_string(lines.size());
                    text += "\n" + line.name + " — " + (d.preview.actor.empty() ? d.baseId : d.preview.actor);
                    if (!d.preview.choice.empty()) text += "\n" + wrapDialogueHistory(std::string(coopText("Choice: ", "Выбор: ")) + d.preview.choice);
                    text += "\n" + wrapDialogueHistory(d.preview.response);
                    buttons.push_back(coopText("Older reply", "Предыдущая"));
                    buttons.push_back(coopText("Newer reply", "Следующая"));
                    break;
                }
                case Page::JournalMembers:
                case Page::DialogueMembers:
                {
                    const bool dialogueView = page == Page::DialogueMembers;
                    text += dialogueView ? coopText("Party conversations (observations only)", "Диалоги отряда (наблюдение)")
                        : coopText("Party journals and known topics", "Журналы отряда и известные темы");
                    std::vector<RemotePlayerId> peers;
                    for (auto id : group.members) if (!session.isLocalPlayer(id)) peers.push_back(id);
                    if (peers.empty()) { text += coopText("\nNo online members.", "\nНет участников в сети."); break; }
                    mJournalIndex %= peers.size(); const auto id = peers[mJournalIndex];
                    text += "\n" + name(session, id) + " (" + std::to_string(mJournalIndex + 1) + "/" + std::to_string(peers.size()) + ")";
                    buttons.push_back(coopText("Next member", "Следующий"));
                    if (!session.partyReady() || !session.isRemotePlayerFresh(id))
                    { text += coopText("\nWaiting for fresh data.", "\nОжидание свежих данных."); break; }
                    if (dialogueView)
                    {
                        const auto found = session.remoteDialogues().find(id);
                        if (!session.isDialogueFresh(id) || found == session.remoteDialogues().end() || !found->second.values.active)
                        { text += coopText("\nNo confirmed active conversation.", "\nНет подтверждённого разговора."); break; }
                        const auto& d = found->second.values;
                        text += "\n" + std::string(coopText("NPC: ", "NPC: ")) + (d.preview.actor.empty() ? d.baseId : d.preview.actor);
                        text += "\n" + cellLabel(d.cell);
                        if (!d.topicId.empty()) text += "\n" + std::string(coopText("Topic: ", "Тема: ")) + d.topicId;
                        if (d.choices.awaiting)
                        {
                            text += coopText("\nWaiting for player's answer", "\nОжидается ответ игрока");
                            text += " (" + std::to_string(d.choices.offered.size()) + ")";
                            if (!d.choices.complete) text += coopText(" [partial]", " [частично]");
                        }
                        if (!d.preview.choice.empty())
                            text += "\n" + wrapDialogueHistory(std::string(coopText("Choice: ", "Выбор: ")) + d.preview.choice);
                        else if (d.choices.selection) text += "\n" + std::string(coopText("Last choice ID: ", "ID последнего ответа: ")) + std::to_string(d.choices.selected);
                        if (!d.preview.response.empty()) text += "\n" + wrapDialogueHistory(d.preview.response);
                        text += coopText("\nOnly the speaking player controls the conversation.", "\nРазговором управляет только собеседник NPC.");
                    }
                    else
                    {
                        const auto found = session.remoteJournals().find(id);
                        if (!session.isJournalFresh(id) || found == session.remoteJournals().end())
                        { text += coopText("\nJournal unavailable.", "\nЖурнал недоступен."); break; }
                        const auto& remote = found->second.values;
                        const auto& local = session.acknowledgedJournal();
                        if (const auto latest = latestUnfinishedPartyQuest(remote))
                            text += "\n" + std::string(coopText("Recent unfinished quest: ", "Последнее незавершённое задание: "))
                                + latest->quest + " (" + std::to_string(latest->index) + ")";
                        if (!remote.complete || !remote.historyComplete) text += coopText("\nPartial journal snapshot.", "\nНеполный снимок журнала.");
                        for (const auto& [quest, progress] : remote.quests)
                            text += "\n" + quest + " : " + std::to_string(progress.index)
                                + (progress.finished ? coopText(" (finished)", " (завершено)") : "");
                        text += coopText("\nKnown topics (read only):", "\nИзвестные темы (только просмотр):");
                        const auto additional = local.revision && local.values.complete
                            ? additionalPartyTopics(local.values, remote) : std::set<std::string>{};
                        for (const auto& topic : remote.topics)
                            text += "\n" + topic + (additional.contains(topic) ? coopText(" [not in your journal]", " [нет в вашем журнале]") : "");
                    }
                    break;
                }
                case Page::QuestDetail:
                {
                    mSelectedQuest.clear(); mQuestViewRevision = group.quests.revision;
                    text += coopText("Shared quest detail", "Сведения о задании");
                    if (!group.id || !session.partyReady() || group.quests.entries.empty()) break;
                    mQuestIndex %= group.quests.entries.size();
                    auto it = group.quests.entries.begin(); std::advance(it, mQuestIndex);
                    mSelectedQuest = it->first; const auto& entry = it->second;
                    text += "\n" + mSelectedQuest + " : " + std::to_string(entry.stage.index);
                    const auto remote = session.remoteJournals().find(entry.owner);
                    if (entry.status == QuestAuthorityStatus::Active && session.isJournalFresh(entry.owner)
                        && remote != session.remoteJournals().end() && session.acknowledgedJournal().revision)
                    {
                        const auto relation = comparePartyJournal(session.acknowledgedJournal().values, remote->second.values, mSelectedQuest);
                        const std::array<const char*, 6> labels{coopText("Unknown","Неизвестно"),coopText("Not started","Не начато"),
                            coopText("Behind","Отстаёт"),coopText("Matched","Совпадает"),coopText("Ahead","Впереди"),coopText("Divergent","Разные ветки")};
                        text += "\n" + std::string(labels[static_cast<unsigned>(relation)]);
                    }
                    if (entry.status != QuestAuthorityStatus::Active || entry.rewardObserved)
                        text += coopText("\nAutomatic follow blocked.", "\nАвтосинхронизация заблокирована.");
                    buttons.push_back(coopText("Next quest", "Далее"));
                    buttons.push_back(follow.following(session, mSelectedQuest, entry.finished)
                        ? coopText("Exclude quest", "Исключить задание") : coopText("Follow progress", "Следить за прогрессом"));
                    text += coopText("\nNo rewards, topic grants or quest map markers.", "\nБез выдачи наград, открытия тем и квестовых меток.");
                    break;
                }
                case Page::World:
                    text += std::string(coopText("Shared world\nWorld revision: ", "Общий мир\nРевизия мира: ")) + std::to_string(session.sharedWorld().revision)
                        + coopText("\nTracked cells: ", "\nОтслеживаемые ячейки: ") + std::to_string(session.cellProgress().size())
                        + coopText("\nWeather and physical world are shared across the server.", "\nПогода и физическое состояние мира общие для сервера.");
                    if (group.id && session.partyReady())
                    {
                        unsigned companions = 0, summons = 0;
                        for (const auto& [key, batch] : session.npcSnapshots())
                        {
                            if (!group.members.contains(key.first) || !session.isNpcSnapshotFresh(key)) continue;
                            for (const auto& actor : batch.actors)
                            {
                                if (actor.summoned) ++summons;
                                else if (actor.companion) ++companions;
                            }
                        }
                        text += "\n" + std::string(coopText("Observed companion snapshots: ", "Наблюдаемые спутники: ")) + std::to_string(companions);
                        text += "\n" + std::string(coopText("Temporary summoned creatures: ", "Временные призванные существа: ")) + std::to_string(summons);
                        buttons.push_back(coopText("Waypoints", "Путевые точки"));
                    }
                    break;
                case Page::Waypoints:
                {
                    const auto& book = group.waypoints;
                    mWaypointRevision = book.revision; mWaypointTarget = 0;
                    text += std::string(coopText("Shared waypoints: ", "Общие точки: ")) + std::to_string(book.points.size()) + "/8";
                    if (!book.points.empty())
                    {
                        mWaypointIndex %= book.points.size();
                        auto point = book.points.begin(); std::advance(point, mWaypointIndex);
                        mWaypointTarget = point->first;
                        text += "\n" + std::string(coopText("Point #", "Точка №")) + std::to_string(point->first)
                            + (book.active == point->first ? coopText(" [active]", " [цель]") : "");
                        text += "\n" + waypointLabel(point->first, point->second);
                        text += "\n" + point->second.description;
                        const std::array<const char*,4> categories{coopText("General","Общее"),coopText("Meeting","Встреча"),coopText("Travel","Путь"),coopText("Supply","Припасы")};
                        text += "\n" + std::string(categories[static_cast<unsigned>(point->second.category)]);
                        text += "\n" + cellLabel(point->second.cell);
                        text += "\n" + std::to_string(static_cast<int>(point->second.position[0])) + ", "
                            + std::to_string(static_cast<int>(point->second.position[1]));
                    }
                    if (session.partyReady() && group.id && session.isLocalPlayer(group.leader))
                    {
                        buttons = {coopText("Back", "Назад"), coopText("Create here", "Создать здесь")};
                        if (mWaypointTarget) { buttons.push_back(coopText("Next", "Далее")); buttons.push_back(coopText("Set goal", "Выбрать цель"));
                            buttons.push_back(coopText("Move here", "Перенести сюда")); }
                        buttons.push_back(coopText("Manage", "Управление"));
                    }
                    else if (mWaypointTarget) buttons.push_back(coopText("Next", "Далее"));
                    break;
                }
                case Page::WaypointSettings:
                    text += std::string(coopText("Member creation: ", "Создание участниками: ")) + (group.waypoints.memberCreate ? coopText("allowed", "разрешено") : coopText("leader only", "только лидер"));
                    mWaypointRevision = group.waypoints.revision; mWaypointTarget = 0;
                    if (!group.waypoints.points.empty())
                    {
                        mWaypointIndex %= group.waypoints.points.size();
                        auto point = group.waypoints.points.begin(); std::advance(point, mWaypointIndex); mWaypointTarget = point->first;
                        text += "\n" + waypointLabel(point->first, point->second);
                    }
                    if (session.partyReady() && session.isLocalPlayer(group.leader))
                    {
                        buttons.push_back(coopText("Toggle creation rights", "Права создания"));
                        if (mWaypointTarget) { buttons.push_back(coopText("Change category", "Сменить категорию")); buttons.push_back(coopText("Remove", "Удалить")); }
                    }
                    break;
                case Page::Settings:
                    { const auto mode = follow.mode(session);
                      text += std::string(coopText("Quest synchronization\n", "Синхронизация квестов\n")) + std::string(mode == QuestFollowMode::Off ? coopText("Disabled", "Выключено")
                          : mode == QuestFollowMode::Progress ? coopText("Progress", "Прогресс") : coopText("Progress and simple completion", "Прогресс и простые завершения"));
                      text += coopText("\nOnly compatible party journal entries. No automatic rewards or script replay.", "\nТолько совместимые записи журнала отряда. Без выдачи наград и повторения скриптов.");
                      text += std::string(coopText("\nProfile identity: ", "\nID профиля: ")) + (group.identity ? std::to_string(group.identity) : coopText("not bound", "не привязан"));
                      text += coopText("\nKeep profile credentials private.", "\nНе передавайте ключ профиля другим.");
                      if (group.id && session.partyReady()) buttons = {coopText("Back", "Назад"), coopText("Off", "Выключить"), coopText("Progress", "Прогресс"), coopText("Include completion", "Включить завершение")};
                    }
                    buttons.push_back(coopText("HUD options", "Настройки HUD"));
                    buttons.push_back("Language / Язык");
                    break;
                case Page::LanguageSettings:
                    text += "Language / Язык\n";
                    text += coopText("Current: ", "Текущий: ");
                    text += coopLanguage == CoopLanguage::Automatic ? "Auto / Авто"
                        : coopLanguage == CoopLanguage::Russian ? "Русский" : "English";
                    text += coopText("\nOnly the cooperative UI is affected. NPC replies retain the speaker's game language.",
                        "\nМеняется только интерфейс кооператива. Реплики NPC остаются на языке игры собеседника.");
                    buttons = {coopText("Back", "Назад"), "Auto / Авто", "Русский", "English"};
                    break;
                case Page::HudSettings:
                    text += coopText("Party HUD (* = last known statistics)", "HUD отряда (* = последние характеристики)");
                    buttons = {coopText("Back", "Назад"),
                        mHudOptions.panel ? coopText("Hide HUD", "Скрыть HUD") : coopText("Show HUD", "Показать HUD"),
                        mHudOptions.map ? coopText("Hide map markers", "Скрыть метки") : coopText("Show map markers", "Показать метки"),
                        mHudOptions.distance ? coopText("Hide distance", "Скрыть дистанцию") : coopText("Show distance", "Показать дистанцию"),
                        mHudOptions.notices ? coopText("Mute quest notices", "Отключить уведомления") : coopText("Quest notices on", "Включить уведомления"),
                        coopText("Appearance", "Внешний вид")};
                    break;
                case Page::HudAppearance:
                    text += std::string(coopText("HUD size: ", "Размер HUD: ")) + std::to_string(mHudOptions.scale) + "%\n"
                        + coopText("Opacity: ", "Непрозрачность: ") + std::to_string(mHudOptions.opacity) + "%";
                    buttons = {coopText("Back", "Назад"), coopText("Size", "Размер"), coopText("Opacity", "Прозрачность"),
                        mHudOptions.nameplates ? coopText("Hide names", "Скрыть имена") : coopText("Show names", "Показать имена"),
                        mHudOptions.direction ? coopText("Hide direction", "Скрыть направление") : coopText("Show direction", "Показать направление"),
                        coopText("Dialogue panel", "Панель диалогов")};
                    break;
                case Page::DialogueSettings:
                    text += std::string(coopText("Dialogue panel size: ", "Размер панели диалогов: ")) + std::to_string(mHudOptions.dialogueScale) + "%\n"
                        + coopText("Dialogue opacity: ", "Прозрачность панели: ") + std::to_string(mHudOptions.dialogueOpacity) + "%";
                    buttons = {coopText("Back", "Назад"),
                        mHudOptions.dialogue ? coopText("Hide dialogue", "Скрыть диалоги") : coopText("Show dialogue", "Показать диалоги"),
                        coopText("Size", "Размер"), coopText("Opacity", "Прозрачность"),
                        mHudOptions.questGoals ? coopText("Hide quest goals", "Скрыть цели") : coopText("Show quest goals", "Показать цели")};
                    break;
                default: return;
            }
            const std::array<std::string, 5> tabs{coopText("Overview", "Обзор"), coopText("Players", "Игроки"),
                coopText("Quests", "Квесты"), coopText("World", "Мир"), coopText("Settings", "Настройки")};
            const int selected = (page == Page::JournalMembers || page == Page::DialogueMembers || page == Page::QuestDetail || page == Page::DialogueHistory) ? 2 : (page == Page::Waypoints || page == Page::WaypointSettings) ? 3 : (page == Page::HudSettings || page == Page::HudAppearance || page == Page::DialogueSettings || page == Page::LanguageSettings) ? 4 : page >= Page::Home && page <= Page::Settings ? static_cast<int>(page) - 1 : 1;
            if (ui.showCoopPanel(text, buttons, tabs, selected, refresh))
            {
                mPage = page; mSession = session.sessionGeneration(); mGame = game; mParty = group.id;
                mLeader = group.leader; mInvitation = group.invitation;
            }
        }
    public:
        void observeGoal(const ClientSession& session, MWGui::WindowManager& ui, const PlayerCell& cell, const std::array<float,3>& position)
        {
            const auto& group = session.party();
            const auto point = group.waypoints.points.find(group.waypoints.active);
            if (!session.partyReady() || !group.id || point == group.waypoints.points.end())
            { mLastGoal.reset(); mReachedGoal = false; return; }
            if (mGoalSession != session.sessionGeneration() || mGoalParty != group.id || mGoalId != point->first || mLastGoal != std::optional<PartyWaypoint>(point->second))
            {
                mGoalSession = session.sessionGeneration(); mGoalParty = group.id; mGoalId = point->first;
                mLastGoal = point->second; mReachedGoal = false;
            }
            const auto distance = waypointDistance(cell, position, point->second);
            if (distance && *distance <= 256. && !mReachedGoal && !ui.isGuiMode())
            {
                mReachedGoal = true;
                if (mHudOptions.notices)
                    ui.messageBox(std::string(coopText("[MT] Shared point reached: ", "[MT] Общая точка достигнута: ")) + waypointLabel(point->first, point->second), MWGui::ShowInDialogueMode_Never);
            }
        }
        const PartyHudOptions& hudOptions() const { return mHudOptions; }
        void loadHudOptions(const std::filesystem::path& path)
        {
            mHudPreference = path;
            mHudOptions = {};
            coopLanguage = CoopLanguage::Automatic;
            std::ifstream in(path);
            int a{}, b{}, c{}, d{};
            if (in >> a >> b >> c >> d && (a == 0 || a == 1) && (b == 0 || b == 1)
                && (c == 0 || c == 1) && (d == 0 || d == 1))
            {
                mHudOptions = {a != 0, b != 0, c != 0, d != 0};
                int names{}, direction{}, scale{}, opacity{};
                if (in >> names >> direction >> scale >> opacity && (names == 0 || names == 1) && (direction == 0 || direction == 1)
                    && scale >= 75 && scale <= 125 && opacity >= 25 && opacity <= 100)
                { mHudOptions.nameplates = names != 0; mHudOptions.direction = direction != 0;
                  mHudOptions.scale = static_cast<unsigned>(scale); mHudOptions.opacity = static_cast<unsigned>(opacity); }
                int dialogue{};
                if (in >> dialogue && (dialogue == 0 || dialogue == 1)) mHudOptions.dialogue = dialogue != 0;
                int dialogueScale{}, dialogueOpacity{}, questGoals{};
                if (in >> dialogueScale >> dialogueOpacity >> questGoals
                    && dialogueScale >= 75 && dialogueScale <= 150 && dialogueOpacity >= 25 && dialogueOpacity <= 100
                    && (questGoals == 0 || questGoals == 1))
                {
                    mHudOptions.dialogueScale = static_cast<unsigned>(dialogueScale);
                    mHudOptions.dialogueOpacity = static_cast<unsigned>(dialogueOpacity);
                    mHudOptions.questGoals = questGoals != 0;
                    int language{};
                    if (in >> language && validCoopLanguage(language)) coopLanguage = static_cast<CoopLanguage>(language);
                }
            }
        }
        bool saveHudOptions() const
        {
            if (mHudPreference.empty()) return false;
            try
            {
                auto temp = mHudPreference; temp += ".tmp";
                std::ofstream out(temp, std::ios::trunc);
                out << mHudOptions.panel << ' ' << mHudOptions.map << ' ' << mHudOptions.distance << ' ' << mHudOptions.notices << ' ' << mHudOptions.nameplates << ' ' << mHudOptions.direction << ' '
                    << mHudOptions.scale << ' ' << mHudOptions.opacity << ' ' << mHudOptions.dialogue << ' '
                    << mHudOptions.dialogueScale << ' ' << mHudOptions.dialogueOpacity << ' ' << mHudOptions.questGoals
                    << ' ' << static_cast<unsigned>(coopLanguage) << '\n';
                out.flush(); out.close();
                if (!out) return false;
                std::filesystem::rename(temp, mHudPreference);
                return true;
            }
            catch (const std::exception&) { return false; }
        }
        void update(ClientSession* session, MWGui::WindowManager& ui, NativeQuestFollow& follow, std::uint64_t game)
        {
            const int choice = ui.readCoopOption();
            const bool request = coopMenuRequested;
            coopMenuRequested = false;
            if (!session) { ui.closeCoopPanel(); mPage = Page::Closed; mNotifiedInvitation = 0;
                mObservedDialogues.clear(); mDialogueNoticeInitialized = false; mNoticeParty = 0; mNoticeWaypointRevision = 0; mQuestNoticeInitialized = false; mNoticeQuestStages.clear(); mPendingQuestNotices.clear(); mLastGoal.reset(); mReachedGoal = false; return; }
            if (mNotificationSession != session->sessionGeneration())
            { mNotificationSession = session->sessionGeneration(); mNotifiedInvitation = 0;
                mObservedDialogues.clear(); mDialogueNoticeInitialized = false; mQuestNoticeInitialized = false;
                mNoticeQuestStages.clear(); mPendingQuestNotices.clear(); mLastGoal.reset(); mReachedGoal = false; mNoticeParty = 0; mNoticeWaypointRevision = 0; }
            if (mNoticeGame != game)
            {
                mNoticeGame = game; mQuestNoticeInitialized = false;
                mNoticeQuestStages.clear(); mPendingQuestNotices.clear();
            }
            const auto invitation = session->party().invitation;
            if (invitation && invitation != mNotifiedInvitation)
                ui.messageBox(std::string(coopText("[MT] Party invitation from ", "[MT] Приглашение в отряд от "))
                    + name(*session, invitation) + coopText(". Open cooperative menu.", ". Откройте меню кооператива."), MWGui::ShowInDialogueMode_Never);
            mNotifiedInvitation = invitation;
            if (session->partyReady())
            {
                const auto& group = session->party();
                if (group.id && mNoticeParty == group.id && mNoticeWaypointRevision
                    && mNoticeWaypointRevision != group.waypoints.revision && mHudOptions.notices)
                    ui.messageBox(coopText("[MT] Party waypoints updated.", "[MT] Путевые точки отряда обновлены."), MWGui::ShowInDialogueMode_Never);
                if (mNoticeParty != group.id) { mQuestNoticeInitialized = false; mNoticeQuestStages.clear(); mPendingQuestNotices.clear(); }
                std::map<std::string, std::pair<int,bool>> stages;
                for (const auto& [id, entry] : group.quests.entries)
                {
                    if (entry.status == QuestAuthorityStatus::Conflict) continue;
                    const auto value = std::make_pair(static_cast<int>(entry.stage.index), entry.finished);
                    stages.emplace(id, value);
                    const auto old = mNoticeQuestStages.find(id);
                    if (mQuestNoticeInitialized && mHudOptions.notices && entry.status == QuestAuthorityStatus::Active
                        && (old == mNoticeQuestStages.end() || value != old->second))
                        mPendingQuestNotices.insert_or_assign(id, value);
                }
                std::erase_if(mPendingQuestNotices, [&](const auto& pending) {
                    const auto entry = group.quests.entries.find(pending.first);
                    return entry == group.quests.entries.end() || entry->second.status != QuestAuthorityStatus::Active
                        || !stages.contains(pending.first) || stages.at(pending.first) != pending.second;
                });
                if (!mHudOptions.notices) mPendingQuestNotices.clear();
                const auto now = std::chrono::steady_clock::now();
                if (!mPendingQuestNotices.empty() && now >= mNextQuestNotice && !ui.isGuiMode()
                    && !ui.isCoopPanelVisible() && !ui.isInteractiveMessageBoxActive())
                {
                    const auto next = mPendingQuestNotices.begin();
                    ui.messageBox(std::string(coopText("[MT] Party journal: ", "[MT] Журнал отряда: ")) + next->first
                        + coopText(" — stage ", " — стадия ") + std::to_string(next->second.first)
                        + (next->second.second ? coopText(" (completed)", " (завершено)") : coopText(" (updated)", " (обновлено)")),
                        MWGui::ShowInDialogueMode_Never);
                    mPendingQuestNotices.erase(next);
                    mNextQuestNotice = now + std::chrono::seconds(3);
                }
                mNoticeQuestStages = std::move(stages); mQuestNoticeInitialized = group.id != 0;
                mNoticeParty = group.id; mNoticeWaypointRevision = group.waypoints.revision;
            }
            if (mDialogueNoticeParty != session->party().id || mDialogueNoticeGame != game || !session->partyReady())
            {
                mDialogueNoticeParty = session->party().id; mDialogueNoticeGame = game;
                mObservedDialogues.clear(); mDialogueNoticeInitialized = false;
            }
            if (session->partyReady() && session->party().id)
            {
                std::map<RemotePlayerId, DialogueValues> active;
                for (auto id : session->party().members)
                {
                    if (session->isLocalPlayer(id) || !session->isDialogueFresh(id)) continue;
                    const auto dialogue = session->remoteDialogues().find(id);
                    if (dialogue == session->remoteDialogues().end() || !dialogue->second.values.active) continue;
                    active.emplace(id, dialogue->second.values);
                    const auto previous = mObservedDialogues.find(id);
                    const auto now = std::chrono::steady_clock::now();
                    if (mDialogueNoticeInitialized && mHudOptions.notices && !mHudOptions.dialogue
                        && !ui.isGuiMode() && !ui.isCoopPanelVisible() && now >= mNextDialogueNotice
                        && (previous == mObservedDialogues.end() || observedDialogueChanged(previous->second, dialogue->second.values)))
                    {
                        const auto& observed = dialogue->second.values;
                        std::string notice = std::string(coopText("[MT] Party conversation: ", "[MT] Диалог участника: ")) + name(*session, id);
                        if (!observed.topicId.empty()) notice += " — " + observed.topicId;
                        if (observed.choices.awaiting) notice += coopText(" (waiting for answer)", " (ожидается ответ)");
                        else if (observed.choices.selection) notice += coopText(" (answer selected)", " (ответ выбран)");
                        ui.messageBox(notice, MWGui::ShowInDialogueMode_Never);
                        mNextDialogueNotice = now + std::chrono::seconds(3);
                    }
                }
                mObservedDialogues = std::move(active); mDialogueNoticeInitialized = true;
            }
            if (ui.isCoopPanelVisible() && (mSession != session->sessionGeneration() || mGame != game
                || mParty != session->party().id || mLeader != session->party().leader
                || mInvitation != session->party().invitation || ui.isInteractiveMessageBoxActive()
                || ui.getMode() != MWGui::GM_None))
            { ui.closeCoopPanel(); mPage = Page::Closed; return; }
            if (choice >= 0)
            {
                const auto page = mPage;
                mPage = Page::Closed;
                if (mSession != session->sessionGeneration() || mGame != game || mParty != session->party().id
                    || mLeader != session->party().leader || mInvitation != session->party().invitation) return;
                if (choice >= 100 && choice <= 104)
                { open(static_cast<Page>(choice - 99), *session, ui, follow, game); return; }
                if (page == Page::Home)
                {
                    if (choice >= 1 && choice <= 4)
                        open(static_cast<Page>(static_cast<int>(Page::Players) + choice - 1), *session, ui, follow, game);
                }
                else if (page != Page::Closed)
                {
                    const auto& group = session->party();
                    if (page == Page::Quests && choice >= 1 && choice <= 4 && group.id && session->partyReady())
                    {
                        mJournalIndex = 0; mQuestIndex = 0; mHistoryIndex = 0;
                        open(choice == 1 ? Page::JournalMembers : choice == 2 ? Page::DialogueMembers
                            : choice == 3 ? Page::QuestDetail : Page::DialogueHistory, *session, ui, follow, game);
                    }
                    else if (page == Page::DialogueHistory)
                    {
                        if (choice == 0) { open(Page::Quests, *session, ui, follow, game); return; }
                        const auto size = session->partyDialogueHistory().lines().size();
                        if (choice == 1 && size && mHistoryIndex < size - 1) ++mHistoryIndex;
                        else if (choice == 2 && mHistoryIndex) --mHistoryIndex;
                        open(Page::DialogueHistory, *session, ui, follow, game);
                    }
                    else if (page == Page::JournalMembers || page == Page::DialogueMembers)
                    {
                        if (choice == 0) open(Page::Quests, *session, ui, follow, game);
                        else if (choice == 1) { ++mJournalIndex; open(page, *session, ui, follow, game); }
                    }
                    else if (page == Page::QuestDetail)
                    {
                        if (choice == 0) open(Page::Quests, *session, ui, follow, game);
                        else if (choice == 1) { ++mQuestIndex; open(page, *session, ui, follow, game); }
                        else if (choice == 2 && session->partyReady() && group.quests.revision == mQuestViewRevision
                            && group.quests.entries.contains(mSelectedQuest))
                        {
                            if (follow.following(*session, mSelectedQuest, group.quests.entries.at(mSelectedQuest).finished))
                                follow.exclude(*session, mSelectedQuest);
                            else follow.allowProgress(*session, mSelectedQuest);
                            open(page, *session, ui, follow, game);
                        }
                    }
                    else if (page == Page::World && choice == 1 && group.id && session->partyReady())
                    { mWaypointIndex = 0; open(Page::Waypoints, *session, ui, follow, game); }
                    else if (page == Page::Waypoints)
                    {
                        if (choice == 0) { open(Page::World, *session, ui, follow, game); return; }
                        const bool leader = session->isLocalPlayer(group.leader) && session->partyReady();
                        if (mWaypointTarget && ((!leader && choice == 1) || (leader && choice == 2)))
                        { ++mWaypointIndex; open(Page::Waypoints, *session, ui, follow, game); return; }
                        if (!leader || group.waypoints.revision != mWaypointRevision) return;
                        if (choice == (mWaypointTarget ? 5 : 2)) { open(Page::WaypointSettings, *session, ui, follow, game); return; }
                        PartyAction action;
                        if (choice == 1) action = PartyAction::WaypointCreate;
                        else if (choice == 3 && mWaypointTarget) action = PartyAction::WaypointSelect;
                        else if (choice == 4 && mWaypointTarget) action = PartyAction::WaypointMove;
                        else return;
                        if (!session->requestWaypoint(action, choice == 1 ? 0 : mWaypointTarget, group.id, mWaypointRevision))
                            ui.messageBox(coopText("[MT] Waypoint request not sent.", "[MT] Запрос точки не отправлен."), MWGui::ShowInDialogueMode_Never);
                    }
                    else if (page == Page::WaypointSettings)
                    {
                        if (choice == 0) { open(Page::Waypoints, *session, ui, follow, game); return; }
                        if (!session->partyReady() || !session->isLocalPlayer(group.leader) || group.waypoints.revision != mWaypointRevision) return;
                        if (choice == 1) session->requestWaypoint(PartyAction::WaypointPermission, 0, group.id, mWaypointRevision);
                        else if (choice == 2 && mWaypointTarget) session->requestWaypoint(PartyAction::WaypointCategory, mWaypointTarget, group.id, mWaypointRevision);
                        else if (choice == 3 && mWaypointTarget) session->requestWaypoint(PartyAction::WaypointRemove, mWaypointTarget, group.id, mWaypointRevision);
                    }
                    else if (page == Page::HudAppearance)
                    {
                        if (choice == 0) { open(Page::HudSettings, *session, ui, follow, game); return; }
                        if (choice == 1) mHudOptions.scale = mHudOptions.scale >= 125 ? 75 : mHudOptions.scale + 25;
                        else if (choice == 2) mHudOptions.opacity = mHudOptions.opacity <= 25 ? 100 : mHudOptions.opacity - 25;
                        else if (choice == 3) mHudOptions.nameplates = !mHudOptions.nameplates;
                        else if (choice == 4) mHudOptions.direction = !mHudOptions.direction;
                        else if (choice == 5) { open(Page::DialogueSettings, *session, ui, follow, game); return; }
                        if (!saveHudOptions()) ui.messageBox(coopText("[MT] Preference not saved.", "[MT] Настройка не сохранена."), MWGui::ShowInDialogueMode_Never);
                        open(Page::HudAppearance, *session, ui, follow, game);
                    }
                    else if (page == Page::DialogueSettings)
                    {
                        if (choice == 0) { open(Page::HudAppearance, *session, ui, follow, game); return; }
                        if (choice == 1) mHudOptions.dialogue = !mHudOptions.dialogue;
                        else if (choice == 2) mHudOptions.dialogueScale = mHudOptions.dialogueScale >= 150 ? 75 : mHudOptions.dialogueScale + 25;
                        else if (choice == 3) mHudOptions.dialogueOpacity = mHudOptions.dialogueOpacity <= 25 ? 100 : mHudOptions.dialogueOpacity - 25;
                        else if (choice == 4) mHudOptions.questGoals = !mHudOptions.questGoals;
                        if (!saveHudOptions()) ui.messageBox(coopText("[MT] Preference not saved.", "[MT] Настройка не сохранена."), MWGui::ShowInDialogueMode_Never);
                        open(Page::DialogueSettings, *session, ui, follow, game);
                    }
                    else if (page == Page::HudSettings)
                    {
                        if (choice == 5) { open(Page::HudAppearance, *session, ui, follow, game); return; }
                        if (choice == 0) { open(Page::Settings, *session, ui, follow, game); return; }
                        if (choice == 1) mHudOptions.panel = !mHudOptions.panel;
                        else if (choice == 2) mHudOptions.map = !mHudOptions.map;
                        else if (choice == 3) mHudOptions.distance = !mHudOptions.distance;
                        else if (choice == 4) mHudOptions.notices = !mHudOptions.notices;
                        if (!saveHudOptions()) ui.messageBox(coopText("[MT] Preference not saved.", "[MT] Настройка не сохранена."), MWGui::ShowInDialogueMode_Never);
                        open(Page::HudSettings, *session, ui, follow, game);
                    }
                    else if (page == Page::LanguageSettings)
                    {
                        if (choice == 0) { open(Page::Settings, *session, ui, follow, game); return; }
                        if (choice >= 1 && choice <= 3)
                        {
                            coopLanguage = static_cast<CoopLanguage>(choice - 1);
                            if (!saveHudOptions()) ui.messageBox(coopText("[MT] Preference not saved.", "[MT] Настройка не сохранена."), MWGui::ShowInDialogueMode_Never);
                            open(Page::LanguageSettings, *session, ui, follow, game);
                        }
                    }
                    else if (page == Page::Settings && choice == (group.id && session->partyReady() ? 5 : 2))
                        open(Page::LanguageSettings, *session, ui, follow, game);
                    else if (page == Page::Settings && choice == (group.id && session->partyReady() ? 4 : 1))
                        open(Page::HudSettings, *session, ui, follow, game);
                    else if (choice == 0) open(Page::Home, *session, ui, follow, game);
                    else if (page == Page::Settings && group.id && session->partyReady() && choice <= 3)
                    {
                        if (!follow.setPreferredMode(*session, static_cast<QuestFollowMode>(choice - 1)))
                            ui.messageBox(coopText("[MT] Preference not saved.", "[MT] Настройка не сохранена."), MWGui::ShowInDialogueMode_Never);
                    }
                    else if (page == Page::Players && session->partyReady())
                    {
                        if (!group.id && group.invitation && mTarget == group.invitation)
                            session->requestParty(choice == 1 ? PartyAction::Accept : PartyAction::Decline, choice == 1 ? mTarget : 0);
                        else if (!group.id && !group.invitation && !mTarget && choice == 1) session->requestParty(PartyAction::Create);
                        else if (group.id && session->isLocalPlayer(group.leader) && choice == 1)
                        { mInviteIndex = 0; open(Page::Invite, *session, ui, follow, game); }
                        else if (group.id && session->isLocalPlayer(group.leader) && choice == 3)
                        { mInviteIndex = 0; open(Page::Transfer, *session, ui, follow, game); }
                        else if (group.id && session->isLocalPlayer(group.leader) && choice == 4)
                        { mInviteIndex = 0; open(Page::Kick, *session, ui, follow, game); }
                        else if (group.id && ((session->isLocalPlayer(group.leader) && choice == 2)
                            || (!session->isLocalPlayer(group.leader) && choice == 1))) session->requestParty(PartyAction::Leave);
                    }
                    else if ((page == Page::Invite || page == Page::Transfer || page == Page::Kick) && session->partyReady() && mTarget)
                    {
                        if (choice == 1) session->requestParty(page == Page::Kick ? (mOfflineTarget ? PartyAction::KickOffline : PartyAction::Kick)
                            : page == Page::Transfer ? PartyAction::TransferLeader : PartyAction::Invite, mTarget);
                        else if (choice == 2) { ++mInviteIndex; open(page, *session, ui, follow, game); }
                    }
                }
            }
            else if (request) open(Page::Home, *session, ui, follow, game);
            else if (ui.isCoopPanelVisible() && ((mPage >= Page::Home && mPage <= Page::Settings)
                || mPage == Page::JournalMembers || mPage == Page::DialogueMembers || mPage == Page::DialogueHistory))
            {
                const auto now = std::chrono::steady_clock::now();
                if (now - mRefresh >= std::chrono::milliseconds(500))
                { mRefresh = now; open(mPage, *session, ui, follow, game, true); }
            }
        }
    };
}

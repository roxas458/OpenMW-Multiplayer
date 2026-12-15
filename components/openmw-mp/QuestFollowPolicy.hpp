#pragma once
namespace mwmp
{
    enum class QuestFollowMode { Off, Progress, Completion };
    inline bool automaticQuestSelected(QuestFollowMode mode, bool finished)
    {
        return mode == QuestFollowMode::Completion || (mode == QuestFollowMode::Progress && !finished);
    }
}

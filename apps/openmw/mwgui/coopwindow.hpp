#pragma once
#include "windowbase.hpp"
#include <MyGUI_Button.h>
#include <MyGUI_ListBox.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_TextIterator.h>
#include <array>
#include <sstream>
#include <vector>

namespace MWGui
{
    // Native modal; no Lua UI or script MessageBox response is used.
    class CoopWindow final : public WindowModal
    {
        std::array<MyGUI::Button*, 5> mTabs{};
        std::array<MyGUI::Button*, 6> mActions{};
        MyGUI::TextBox* mHeading = nullptr;
        MyGUI::ListBox* mRows = nullptr;
        std::vector<std::string> mLines;
        int mChoice = -1;
        void tabClicked(MyGUI::Widget* sender)
        {
            for (std::size_t i = 0; i < mTabs.size(); ++i)
                if (sender == mTabs[i]) { mChoice = 100 + static_cast<int>(i); break; }
        }
        void actionClicked(MyGUI::Widget* sender)
        {
            for (std::size_t i = 0; i < mActions.size(); ++i)
                if (sender == mActions[i] && mActions[i]->getVisible()) { mChoice = static_cast<int>(i); break; }
        }
    public:
        CoopWindow() : WindowModal("openmw_coop_window.layout")
        {
            getWidget(mHeading, "Heading");
            getWidget(mRows, "Rows");
            for (std::size_t i = 0; i < mTabs.size(); ++i)
            {
                getWidget(mTabs[i], "Tab" + std::to_string(i));
                mTabs[i]->eventMouseButtonClick += MyGUI::newDelegate(this, &CoopWindow::tabClicked);
            }
            for (std::size_t i = 0; i < mActions.size(); ++i)
            {
                getWidget(mActions[i], "Action" + std::to_string(i));
                mActions[i]->eventMouseButtonClick += MyGUI::newDelegate(this, &CoopWindow::actionClicked);
            }
            mControllerButtons.mB = "#{Interface:Close}";
            mControllerScrollWidget = mRows;
        }
        void present(std::string_view text, const std::vector<std::string>& actions,
            const std::array<std::string, 5>& tabs, int selected, bool refresh)
        {
            std::istringstream input{std::string(text)};
            std::string line;
            std::vector<std::string> lines;
            std::getline(input, line);
            mHeading->setCaption(MyGUI::UString(line));
            while (std::getline(input, line)) if (!line.empty()) lines.push_back(std::move(line));
            if (lines != mLines)
            {
                if (refresh && lines.size() == mLines.size())
                {
                    for (std::size_t i = 0; i < lines.size(); ++i)
                        if (lines[i] != mLines[i]) mRows->setItemNameAt(i, MyGUI::UString(MyGUI::TextIterator::toTagsString(lines[i])));
                }
                else
                {
                    mRows->removeAllItems();
                    for (const auto& row : lines) mRows->addItem(MyGUI::UString(MyGUI::TextIterator::toTagsString(row)));
                }
                mLines = std::move(lines);
            }
            for (std::size_t i = 0; i < mTabs.size(); ++i)
            {
                mTabs[i]->setCaption(MyGUI::UString(tabs[i]));
                mTabs[i]->setStateSelected(static_cast<int>(i) == selected);
            }
            for (std::size_t i = 0; i < mActions.size(); ++i)
            {
                mActions[i]->setVisible(i < actions.size());
                if (i < actions.size()) mActions[i]->setCaption(MyGUI::UString(actions[i]));
            }
            if (!refresh)
            {
                mChoice = -1;
                center();
                if (!isVisible()) setVisible(true);
            }
        }
        int takeChoice() { const int result = mChoice; mChoice = -1; return result; }
        void clear() override { if (isVisible()) setVisible(false); mChoice = -1; mLines.clear(); mRows->removeAllItems(); }
        MyGUI::Widget* getDefaultKeyFocus() override { return mTabs[0]; }
    };
}

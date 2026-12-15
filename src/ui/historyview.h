// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "calculator.h"
#include "ui/scroll_view.h"

#include <functional>
#include <memory>

class HistoryRows;

namespace cutefish::ui {
class Menu;
}

class HistoryView : public cutefish::ui::ScrollView
{
public:
    HistoryView();
    ~HistoryView() override;

    void setEntries(const std::vector<Calculator::HistoryEntry>& entries);
    size_t count() const;
    void clearSelection();

    std::function<void(size_t)> onRecall;
    std::function<void(size_t, bool expression)> onCopy;
    std::function<void(size_t)> onDelete;

protected:
    void layout() override;

private:
    HistoryRows* m_rows;
    std::unique_ptr<cutefish::ui::Menu> m_menu;
    std::optional<size_t> m_selected;
    bool m_scrollToTop = false;
    bool m_scrollToSelection = false;
};

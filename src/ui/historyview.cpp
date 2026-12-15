// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "historyview.h"

#include "colors.h"

#include "base/i18n.h"
#include "ui/button.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"

#include <algorithm>

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace {

constexpr double rowHeight = 49;
constexpr double headingHeight = 25;
constexpr double actionHeight = 37;
constexpr double padding = 14;
constexpr double actionWidth = 35;
constexpr double actionGap = 5;
constexpr double actionButtonHeight = 28;

class HistoryAction final : public Button
{
public:
    HistoryAction(const char* glyph, const std::string& description, bool destructive = false)
        : m_glyph(addChild<Icon>(glyph, 16))
        , m_destructive(destructive)
    {
        setToolTip(description);
        if (m_destructive)
            m_glyph->setColor(Color::rgb(0xFFFFFF));
    }

protected:
    void layout() override
    {
        Button::layout();
        constexpr double iconSize = 16;
        m_glyph->setGeometry({(geometry().width - iconSize) / 2, (geometry().height - iconSize) / 2, iconSize, iconSize});
    }

    void paint(Painter& painter) override
    {
        Button::paint(painter);
        if (m_destructive)
            painter.fillRoundedRect(localRect().adjusted(1, 1, -1, -1), 7,
                                    color(CalculatorColor::HistoryDelete).withAlpha(0.92));
    }

private:
    Icon* m_glyph;
    bool m_destructive;
};

class HistoryRow final : public View
{
public:
    explicit HistoryRow(size_t index)
        : heading(addChild<Label>())
        , expression(addChild<Label>())
        , result(addChild<Label>())
        , copy(addChild<HistoryAction>("history-copy", tr("Copy result")))
        , remove(addChild<HistoryAction>("history-trash", tr("Delete calculation"), true))
    {
        setName("history:row:" + std::to_string(index));
        heading->setName("history:day");
        heading->setFontSize(11);
        heading->setWeight(600);
        heading->setColor(CalculatorColor::SecondaryText);
        expression->setName("history:entry");
        expression->setFontSize(11);
        expression->setColor(CalculatorColor::SecondaryText);
        expression->setElide(Label::Elide::Middle);
        result->setName("history:result");
        result->setFontSize(15);
        result->setElide(Label::Elide::Middle);
        copy->setName("history:copy");
        remove->setName("history:delete");
        setSelected(false);
    }

    void setSelected(bool selected)
    {
        m_selected = selected;
        copy->setVisible(selected);
        remove->setVisible(selected);
        requestPaint();
    }

    double height() const
    {
        return rowHeight + (heading->isVisible() ? headingHeight : 0) + (m_selected ? actionHeight : 0);
    }

    bool acceptsPointer() const override { return true; }

    Label* heading;
    Label* expression;
    Label* result;
    Button* copy;
    Button* remove;
    std::function<void(bool)> onSelected;

protected:
    void pointerRelease(const PointerEvent& event) override
    {
        if (localRect().contains(event.position) && (event.button == MouseButton::Left || event.button == MouseButton::Right))
            onSelected(event.button == MouseButton::Right);
    }

    void paint(Painter& painter) override
    {
        const double top = heading->isVisible() ? headingHeight : 0;
        const double width = geometry().width;
        if (heading->isVisible()) {
            const double hairline = 1 / painter.scale();
            painter.fillRect({padding, top - hairline, width - 2 * padding, hairline},
                             color(CalculatorColor::HistoryDivider));
        }
        if (m_selected) {
            painter.fillRoundedRect({7, top, width - 14, rowHeight + actionHeight - 3}, 7,
                                    color(CalculatorColor::HistorySelected));
            painter.fillRoundedRect({7, top + 9, 2, rowHeight - 18}, 1, color(ColorId::Highlight));
        }
        painter.fillRect({padding, geometry().height - 1, width - 2 * padding, 1},
                         color(CalculatorColor::HistoryDivider));
    }

    void layout() override
    {
        const double width = std::max(0.0, geometry().width - 2 * padding);
        const double top = heading->isVisible() ? headingHeight : 0;
        heading->setGeometry({padding, 4, width, 17});
        expression->setGeometry({padding, top + 6, width, 16});
        result->setGeometry({padding, top + 22, width, 22});
        const double right = geometry().width - padding;
        const double actionsY = top + rowHeight;
        copy->setGeometry({right - 2 * actionWidth - actionGap, actionsY, actionWidth, actionButtonHeight});
        remove->setGeometry({right - actionWidth, actionsY, actionWidth, actionButtonHeight});
    }

private:
    bool m_selected = false;
};

} // namespace

class HistoryRows : public View
{
public:
    HistoryRow* addRow()
    {
        auto* row = addChild<HistoryRow>(rows.size());
        rows.push_back(row);
        return row;
    }

    double heightForWidth(double) const override
    {
        double height = 6;
        for (const auto* row : rows)
            height += row->height();
        return height;
    }

    std::vector<HistoryRow*> rows;

protected:
    void layout() override
    {
        double y = 4;
        for (auto* row : rows) {
            row->setGeometry({0, y, geometry().width, row->height()});
            y += row->height();
        }
    }
};

HistoryView::HistoryView()
    : m_rows(setContent<HistoryRows>())
    , m_menu(std::make_unique<Menu>())
{
    setName("history");
    m_menu->addItem(tr("Copy Expression"), [this] {
        if (m_selected && onCopy)
            onCopy(count() - 1 - *m_selected, true);
    });
    m_menu->addItem(tr("Copy Result"), [this] {
        if (m_selected && onCopy)
            onCopy(count() - 1 - *m_selected, false);
    });
    m_menu->addSeparator();
    m_menu->addItem(tr("Delete"), [this] {
        if (m_selected && onDelete)
            onDelete(count() - 1 - *m_selected);
    });
}

HistoryView::~HistoryView() = default;

void HistoryView::setEntries(const std::vector<Calculator::HistoryEntry>& entries)
{
    const size_t oldCount = count();
    m_scrollToTop = entries.size() > oldCount;
    if (entries.size() != oldCount)
        clearSelection();
    while (count() > entries.size()) {
        auto* row = m_rows->rows.back();
        m_rows->rows.pop_back();
        m_rows->takeChild(row);
    }

    const std::string today = Calculator::currentHistoryDay();
    // Model indices are chronological. The visible row order is reversed.
    for (size_t i = 0; i < entries.size(); ++i) {
        if (i == count()) {
            HistoryRow* row = m_rows->addRow();
            row->onSelected = [this, i, row](bool contextMenu) {
                if (m_selected)
                    m_rows->rows[*m_selected]->setSelected(false);
                m_selected = i;
                row->setSelected(true);
                m_scrollToSelection = !contextMenu;
                m_rows->requestLayout();
                requestLayout();
                if (contextMenu)
                    m_menu->popupFor(row->expression);
                else if (onRecall)
                    onRecall(count() - 1 - i);
            };
            row->copy->onClicked = [this, i] {
                if (onCopy)
                    onCopy(count() - 1 - i, false);
            };
            row->remove->onClicked = [this, i] {
                // The model update can remove this button and its callback.
                const auto remove = onDelete;
                if (remove)
                    remove(count() - 1 - i);
            };
        }
        const size_t index = entries.size() - 1 - i;
        const auto& entry = entries[index];
        auto* row = m_rows->rows[i];
        row->heading->setText(entry.day == today ? tr("Today") : entry.day);
        row->heading->setVisible(i == 0 || entry.day != entries[index + 1].day);
        row->expression->setText(entry.expression);
        row->result->setText(entry.result);
        row->setSelected(m_selected == i);
    }
    m_rows->requestLayout();
    requestLayout();
}

size_t HistoryView::count() const
{
    return m_rows->rows.size();
}

void HistoryView::layout()
{
    ScrollView::layout();
    if (m_scrollToTop && geometry().width > 0) {
        m_scrollToTop = false;
        setScrollPosition({0, 0});
    }
    if (m_scrollToSelection && m_selected) {
        m_scrollToSelection = false;
        double top = 4;
        for (size_t i = 0; i < *m_selected; ++i)
            top += m_rows->rows[i]->height();
        ensureVisible({0, top, geometry().width, m_rows->rows[*m_selected]->height()});
    }
}

void HistoryView::clearSelection()
{
    if (!m_selected)
        return;
    m_rows->rows[*m_selected]->setSelected(false);
    m_selected.reset();
    m_scrollToSelection = false;
    m_rows->requestLayout();
    requestLayout();
}

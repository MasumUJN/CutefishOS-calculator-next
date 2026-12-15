// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "calculator.h"
#include "conversion_engine.h"
#include "scientific_evaluator.h"
#include "ui/view.h"

#include <functional>
#include <memory>

class ExpressionField;
namespace cutefish::ui { class Menu; }

class ConversionView final : public cutefish::ui::View
{
public:
    ConversionView();
    ~ConversionView() override;
    void openCategoryMenu(cutefish::ui::View* trigger);
    void press(std::string_view key);
    void pasteKey(std::string_view key);
    void finishPaste() { refresh(); }
    void setError(const char* message);
    const std::string& input() const { return m_entry.expression(); }
    const std::string& result() const { return m_result; }
    std::function<void()> onChanged;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter&) override;

private:
    void refresh();
    void swapUnits();
    void setCategory(size_t index);
    void openUnitMenu(bool source);
    void notifyChanged();

    Calculator m_entry;
    ScientificEvaluator m_evaluator;
    ConversionEngine::Category m_group = ConversionEngine::Category::Speed;
    bool m_newEntry = false;
    std::optional<long double> m_converted;
    std::string m_result;
    ExpressionField* m_source;
    ExpressionField* m_target;
    size_t m_sourceUnit = 0;
    size_t m_targetUnit = 1;
    class InlineControl;
    InlineControl* m_from;
    InlineControl* m_to;
    InlineControl* m_swap;
    std::unique_ptr<cutefish::ui::Menu> m_menu;
};

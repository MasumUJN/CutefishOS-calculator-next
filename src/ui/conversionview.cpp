// SPDX-License-Identifier: BSD-3-Clause
#include "conversionview.h"
#include "colors.h"
#include "expressionfield.h"
#include "base/i18n.h"
#include "ui/button.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/painter.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace {
using Category = ConversionEngine::Category;
constexpr std::pair<Category, const char*> categories[] = {
    {Category::Length, "Length"}, {Category::Area, "Area"}, {Category::Volume, "Volume"},
    {Category::Mass, "Mass"}, {Category::Temperature, "Temperature"}, {Category::Time, "Time"},
    {Category::Speed, "Speed"}, {Category::Acceleration, "Acceleration"}, {Category::Angle, "Angle"},
    {Category::Energy, "Energy"}, {Category::Power, "Power"}, {Category::Pressure, "Pressure"},
    {Category::Force, "Force"}, {Category::Frequency, "Frequency"}, {Category::DigitalStorage, "Digital Storage"},
    {Category::DataRate, "Data Rate"}, {Category::FuelConsumption, "Fuel Consumption"},
};

std::string fullPrecision(long double number)
{
    char buffer[128];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), number);
    return result.ec == std::errc{} ? std::string(buffer, result.ptr) : std::string{};
}

std::string formattedResult(long double number)
{
    constexpr int DecimalPlaces = 4;
    const auto magnitude = std::abs(number);
    // Keep very small values visible and very large results short enough to read.
    const auto notation = magnitude >= 1e7L || (magnitude > 0 && magnitude < 0.00005L)
        ? std::chars_format::scientific : std::chars_format::fixed;
    char buffer[128];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), number, notation, DecimalPlaces);
    if (result.ec != std::errc{})
        return {};

    char* exponent = std::find(buffer, result.ptr, 'e');
    char* end = exponent;
    while (end > buffer && end[-1] == '0')
        --end;
    if (end > buffer && end[-1] == '.')
        --end;
    if (exponent == result.ptr && end - buffer == 2 && buffer[0] == '-' && buffer[1] == '0')
        return "0";
    std::string text(buffer, end);
    text.append(exponent, result.ptr);
    return text;
}

bool numberKey(std::string_view key)
{
    return key == "." || (key.size() == 1 && key.front() >= '0' && key.front() <= '9');
}
}

class ConversionView::InlineControl final : public Button
{
public:
    InlineControl(const char* glyph, bool showUnit)
        : m_icon(addChild<Icon>(glyph, showUnit ? 12 : 16))
        , m_unit(showUnit ? addChild<Label>() : nullptr)
    {
        if (m_unit) {
            m_unit->setFontSize(12);
            m_unit->setTextAlignment(Label::TextAlignment::Right);
            m_unit->setVerticallyCentered(true);
            m_unit->setElide(Label::Elide::Right);
        }
        updateInk(false);
    }

    void setUnit(std::string_view unit)
    {
        m_unit->setText(std::string(unit));
    }

    double unitWidth() const { return m_unit->sizeHint().width; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double height = geometry().height;
        if (m_unit) {
            m_unit->setGeometry({0, 0, width - 23, height});
            m_icon->setGeometry({width - 17, (height - 12) / 2, 12, 12});
        } else {
            m_icon->setGeometry({(width - 16) / 2, (height - 16) / 2, 16, 16});
        }
    }

    void paint(Painter& painter) override
    {
        if (hasVisibleFocus())
            painter.drawRoundedRect(localRect().adjusted(1, 1, -1, -1), {4, 0, themeCorners()},
                                    Color{0, 0, 0, 0}, 1 / painter.scale(), color(ColorId::ButtonFocusRing));
    }

    void pointerEnter() override { updateInk(true); }
    void pointerLeave() override { updateInk(false); }

private:
    void updateInk(bool hovered)
    {
        const ColorRecipe ink = hovered ? ColorRecipe(ColorId::Text) : ColorRecipe(CalculatorColor::SecondaryText);
        m_icon->setColor(ink);
        if (m_unit)
            m_unit->setColor(ink);
    }

    Icon* m_icon;
    Label* m_unit;
};

ConversionView::ConversionView()
    : m_source(addChild<ExpressionField>())
    , m_target(addChild<ExpressionField>())
    , m_from(addChild<InlineControl>("convert-unit", true))
    , m_to(addChild<InlineControl>("convert-unit", true))
    , m_swap(addChild<InlineControl>("convert-swap", false))
{
    setName("convert");
    m_source->setName("convert-source-display");
    m_target->setName("convert-target-display");
    m_source->label()->setName("convert-input");
    m_target->label()->setName("convert-result");
    m_from->setName("convert-from");
    m_to->setName("convert-to");
    m_swap->setName("convert-swap");
    m_swap->setToolTip(tr("Swap units"));
    m_from->setToolTip(tr("Source unit"));
    m_to->setToolTip(tr("Target unit"));
    m_from->onClicked = [this] { openUnitMenu(true); };
    m_to->onClicked = [this] { openUnitMenu(false); };
    m_swap->onClicked = [this] { swapUnits(); };
    refresh();
}

ConversionView::~ConversionView() = default;

void ConversionView::press(std::string_view key)
{
    if (key == "=") {
        if (const auto value = m_evaluator.evaluate(input()).value) {
            m_entry.recallExpression(fullPrecision(*value));
            m_newEntry = true;
        }
    } else if (m_newEntry && key == Calculator::Sign) {
        if (const auto value = m_evaluator.evaluate(input()).value)
            m_entry.recallExpression(fullPrecision(-*value));
    } else if (input().size() < ScientificEvaluator::MaximumExpressionBytes - 3
               || key == Calculator::Clear || key == Calculator::Backspace) {
        pasteKey(key);
    }
    notifyChanged();
}

void ConversionView::pasteKey(std::string_view key)
{
    if (m_newEntry && numberKey(key))
        m_entry.press(Calculator::Clear);
    m_newEntry = false;
    m_entry.press(key);
}

void ConversionView::setError(const char* message)
{
    m_source->setError(message);
}

void ConversionView::refresh()
{
    const auto units = ConversionEngine::units(m_group);
    const auto source = units[m_sourceUnit].name;
    const auto target = units[m_targetUnit].name;
    m_from->setUnit(source);
    m_to->setUnit(target);
    requestLayout();
    const auto value = m_evaluator.evaluate(input()).value;
    m_converted = value ? ConversionEngine::convert(m_group, *value, source, target) : std::nullopt;
    m_result = m_converted ? formattedResult(*m_converted) : std::string{};
    m_source->setText(input().empty() ? "0" : input());
    m_target->setText(m_result.empty() ? "—" : m_result);
}

void ConversionView::swapUnits()
{
    // Continue from the full converted value, with rounding only in the display.
    if (m_converted) {
        m_entry.recallExpression(fullPrecision(*m_converted));
        m_newEntry = true;
    }
    std::swap(m_sourceUnit, m_targetUnit);
    notifyChanged();
}

void ConversionView::setCategory(size_t index)
{
    const Category group = categories[index].first;
    if (m_group != group) {
        m_group = group;
        m_sourceUnit = group == Category::Temperature ? 1 : 0;
        m_targetUnit = m_sourceUnit + 1;
    }
    notifyChanged();
}

void ConversionView::openCategoryMenu(View* trigger)
{
    m_menu = std::make_unique<Menu>();
    m_menu->setMinimumWidth(156);
    for (size_t i = 0; i < std::size(categories); ++i) {
        const auto& [category, name] = categories[i];
        const size_t item = m_menu->addItem(tr(name), [this, i] { setCategory(i); });
        m_menu->setItemChecked(item, category == m_group);
    }
    m_menu->popupFor(trigger);
}

void ConversionView::openUnitMenu(bool source)
{
    m_menu = std::make_unique<Menu>();
    m_menu->setMinimumWidth(112);
    const auto units = ConversionEngine::units(m_group);
    for (size_t i = 0; i < units.size(); ++i) {
        const size_t item = m_menu->addItem(std::string(units[i].name), [this, source, i] {
            (source ? m_sourceUnit : m_targetUnit) = i;
            notifyChanged();
        });
        m_menu->setItemChecked(item, i == (source ? m_sourceUnit : m_targetUnit));
    }
    auto* trigger = source ? m_from : m_to;
    const double width = m_menu->implicitSize(window()).width;
    const RectF anchor = trigger->localRect();
    m_menu->popupFor(trigger, 2, RectF{anchor.right() - width, 0, width, anchor.height});
}

void ConversionView::notifyChanged()
{
    refresh();
    if (onChanged)
        onChanged();
}

namespace {
constexpr double Edge = 14;
constexpr double SwapWidth = 30;
}

void ConversionView::layout()
{
    const double width = geometry().width;
    const double middle = geometry().height / 2;
    const double unitWidth = std::clamp(std::max(m_from->unitWidth(), m_to->unitWidth()) + 24, 50.0, 90.0);
    const double unitsX = width - Edge - unitWidth;
    m_source->setGeometry({0, middle - 47.5, unitsX + 3, 39});
    m_target->setGeometry({0, middle + 8.5, unitsX + 3, 39});
    m_from->setGeometry({unitsX, middle - 42.5, unitWidth, 29});
    m_to->setGeometry({unitsX, middle + 13.5, unitWidth, 29});
    m_swap->setGeometry({Edge, middle - 13, SwapWidth, 26});
}

void ConversionView::paint(Painter& painter)
{
    const double hairline = 1 / painter.scale();
    const double y = geometry().height / 2;
    const double start = Edge + SwapWidth + 4;
    painter.fillRect({start, y - hairline / 2, geometry().width - start - Edge, hairline},
                     color(CalculatorColor::HistoryDivider));
}

// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calculatorwindow.h"

#include "colors.h"
#include "conversionview.h"
#include "expressionfield.h"
#include "historyview.h"
#include "keypad.h"
#include "programmerview.h"

#include "base/i18n.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window_header.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace {

class HeaderAction final : public View
{
public:
    static constexpr double GlyphSize = 18;

    explicit HeaderAction(std::string glyph)
        : m_icon(addChild<Icon>(std::move(glyph), GlyphSize))
    {
        setName("calculator-header-action");
    }

    bool acceptsPointer() const override { return true; }
    std::function<void()> onClicked;
    void setActive(bool active) { m_active = active; requestPaint(); }

protected:
    void layout() override
    {
        m_icon->setGeometry({(geometry().width - GlyphSize) / 2, (geometry().height - GlyphSize) / 2,
                             GlyphSize, GlyphSize});
    }
    void paint(Painter& painter) override
    {
        const ColorId fill = m_pressed ? ColorId::ButtonBackgroundPressed : ColorId::ButtonBackgroundHovered;
        const double opacity = (m_hovered || m_pressed) ? 0.86 : m_active ? 0.62 : 0.28;
        const RectF bounds = localRect();
        const double radius = bounds.height / 2;
        painter.fillRoundedRect(bounds, radius, color(fill).withAlpha(opacity));
        const bool dark = Theme::current().darkMode;
        const Color white = Color::rgb(0xffffff);
        const Color black = Color::rgb(0x000000);
        const LinearGradient shine{{bounds.x, bounds.y}, {bounds.x, bounds.bottom()},
                                   {{0.00, white.withAlpha(dark ? 0.25 : 0.82)},
                                    {0.08, white.withAlpha(dark ? 0.13 : 0.49)},
                                    {0.34, white.withAlpha(dark ? 0.045 : 0.12)},
                                    {0.60, white.withAlpha(0)},
                                    {0.92, black.withAlpha(dark ? 0.12 : 0.09)},
                                    {1.00, white.withAlpha(dark ? 0.12 : 0.32)}}};
        painter.fillRoundedRect(bounds, radius, shine);
    }
    void pointerEnter() override { m_hovered = true; requestPaint(); }
    void pointerLeave() override { m_hovered = false; requestPaint(); }
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left) { m_pressed = true; requestPaint(); }
    }
    void pointerRelease(const PointerEvent& event) override
    {
        if (!m_pressed) return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked) onClicked();
    }

private:
    Icon* m_icon;
    bool m_active = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

class CalculatorHeaderActions final : public View
{
public:
    CalculatorHeaderActions()
        : mode(addChild<HeaderAction>("calculator-mode"))
        , history(addChild<HeaderAction>("calculator-history"))
    {
        mode->setName("calculator-mode-selector");
        history->setName("calculator-history-toggle");
        mode->setToolTip("Calculator mode");
        history->setToolTip("Calculation history (Ctrl+H)");
    }
    bool acceptsPointer() const override { return false; }
    HeaderAction* mode;
    HeaderAction* history;
protected:
    void layout() override
    {
        constexpr double button = 30;
        constexpr double horizontalPadding = 10;
        history->setGeometry({horizontalPadding, (geometry().height - button) / 2, button, button});
        const double inset = (geometry().height - button) / 2;
        mode->setGeometry({std::max(0.0, geometry().width - button - inset), inset, button, button});
    }
};

} // namespace

static std::string_view trimScientificInput(std::string_view expression)
{
    while (!expression.empty() && std::isspace(static_cast<unsigned char>(expression.back())))
        expression.remove_suffix(1);
    return expression;
}

static bool scientificNeedsOperand(std::string_view expression)
{
    expression = trimScientificInput(expression);
    if (expression.empty())
        return true;
    for (std::string_view suffix : {"+", "-", "−", "×", "÷", "*", "/", "^", "(", ","}) {
        if (expression.ends_with(suffix))
            return true;
    }
    return false;
}

static std::optional<size_t> trailingScientificNumber(std::string_view expression)
{
    expression = trimScientificInput(expression);
    for (size_t at = 0; at < expression.size();) {
        const unsigned char c = expression[at];
        if (std::isalpha(c)) {
            // Digits in names such as log2 are part of that name.
            do {
                ++at;
            } while (at < expression.size() && std::isalnum(static_cast<unsigned char>(expression[at])));
        } else if (std::isdigit(c) || c == '.') {
            long double number;
            const char* end = expression.data() + expression.size();
            const auto parsed = std::from_chars(expression.data() + at, end, number, std::chars_format::general);
            if (parsed.ec == std::errc{} && parsed.ptr == end)
                return at;
            at = parsed.ptr > expression.data() + at ? size_t(parsed.ptr - expression.data()) : at + 1;
        } else {
            ++at;
        }
    }
    return std::nullopt;
}

static void appendScientificNumber(std::string& expression, std::string_view key)
{
    const auto start = trailingScientificNumber(expression);
    if (key == ".") {
        if (!start)
            expression += "0.";
        else if (expression.find_first_of(".eE", *start) == std::string::npos)
            expression += '.';
        return;
    }

    if (!start) {
        expression += key == "00" ? "0" : key;
        return;
    }
    if (expression[*start] == '0' && expression.find_first_not_of('0', *start) == std::string::npos) {
        if (key.front() != '0')
            expression.replace(*start, std::string::npos, key);
        return;
    }
    expression += key;
}

static size_t includeScientificSign(std::string_view expression, size_t operand)
{
    const auto prefix = trimScientificInput(expression.substr(0, operand));
    for (std::string_view sign : {"+", "-", "−"}) {
        if (prefix.ends_with(sign) && scientificNeedsOperand(prefix.substr(0, prefix.size() - sign.size())))
            return prefix.size() - sign.size();
    }
    return operand;
}

static size_t scientificRecallPosition(std::string_view expression)
{
    if (scientificNeedsOperand(expression))
        return expression.size();

    const auto number = trailingScientificNumber(expression);
    return number ? includeScientificSign(expression, *number) : 0;
}

static std::optional<size_t> scientificOperandStart(std::string_view expression)
{
    // Ignore postfix operators while locating the operand. They remain
    // inside the function or sign change applied to it.
    auto primary = trimScientificInput(expression);
    while (primary.ends_with("%") || primary.ends_with("!")) {
        primary.remove_suffix(1);
        primary = trimScientificInput(primary);
    }

    if (const auto number = trailingScientificNumber(primary))
        return includeScientificSign(primary, *number);

    if (primary.ends_with(")")) {
        size_t depth = 0;
        for (size_t i = primary.size(); i > 0;) {
            --i;
            if (primary[i] == ')') {
                ++depth;
            } else if (primary[i] == '(' && --depth == 0) {
                size_t name = i;
                while (name > 0 && std::isalnum(static_cast<unsigned char>(primary[name - 1])))
                    --name;
                if (name < i && std::isalpha(static_cast<unsigned char>(primary[name])))
                    i = name;
                return includeScientificSign(primary, i);
            }
        }
        return std::nullopt;
    }

    for (std::string_view constant : {"pi", "π", "ans", "e"}) {
        if (primary.ends_with(constant)) {
            const size_t start = primary.size() - constant.size();
            if (scientificNeedsOperand(primary.substr(0, start)))
                return includeScientificSign(primary, start);
        }
    }
    return std::nullopt;
}

static std::string formatScientific(long double value, int precision = 15)
{
    if (value == 0) return "0";
    char buffer[128];
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::general, precision);
    if (error != std::errc{}) return {};
    std::string result(buffer, end);
    const size_t exponent = result.find_first_of("eE");
    const size_t endMantissa = exponent == std::string::npos ? result.size() : exponent;
    if (const size_t point = result.find('.'); point != std::string::npos && point < endMantissa) {
        size_t trim = endMantissa;
        while (trim > point + 1 && result[trim - 1] == '0') --trim;
        if (trim == point + 1) --trim;
        result.erase(trim, endMantissa - trim);
    }
    return result;
}

// The keypad key a keyboard key stands for; empty for none.
static std::string keypadKey(const KeyEvent& event)
{
    if ((event.modifiers & AltModifier) && (event.text == "-" || event.text == "−"))
        return std::string(Calculator::Sign);
    if (event.modifiers & (ControlModifier | AltModifier | SuperModifier))
        return {};
    switch (event.key) {
    case key::Return:
    case key::KeypadEnter:
        return "=";
    case key::BackSpace:
        return Keypad::Backspace;
    case key::Escape:
    case key::Delete:
        return Keypad::Clear;
    default:
        break;
    }
    const std::string& text = event.text;
    if (text.size() == 1 && text[0] >= '0' && text[0] <= '9')
        return text;
    if (text == "." || text == ",")
        return ".";
    if (text == "*" || text == "x" || text == "X")
        return "×";
    if (text == "/")
        return "÷";
    if (text == "-")
        return "−";
    if (text == "+" || text == "%" || text == "=")
        return text;
    if (text == "^" || text == "(" || text == ")")
        return text;
    if (text == "±")
        return std::string(Calculator::Sign);
    return {};
}

class CalculatorWindow::Root : public View
{
public:
    Root()
        : header(addChild<WindowHeader>(HeaderHeight))
        , history(addChild<HistoryView>())
        , expression(addChild<ExpressionField>())
        , keypad(addChild<Keypad>())
        , actions(header->setContent<CalculatorHeaderActions>())
    {
        header->setMaximizeEnabled(false);
    }

    bool acceptsPointer() const override { return false; }
    bool acceptsFocus() const override { return true; }

    std::function<bool(const KeyEvent&)> onKeyPress;
    std::function<bool(const KeyEvent&)> onKeyRelease;

    WindowHeader* header;
    HistoryView* history;
    ExpressionField* expression;
    ConversionView* conversion = nullptr;
    ProgrammerView* programmer = nullptr;
    Keypad* keypad;
    CalculatorHeaderActions* actions;
    bool historyVisible = false;

protected:
    bool keyPress(const KeyEvent& event) override { return onKeyPress && onKeyPress(event); }
    bool keyRelease(const KeyEvent& event) override { return onKeyRelease && onKeyRelease(event); }

    void paint(Painter& painter) override
    {
        const RectF bounds = localRect();
        painter.save();
        painter.clipRoundedRect(bounds, Theme::current().windowRadius, themeCorners());
        painter.fillRect(bounds, color(CalculatorColor::WindowBackground));
        if (historyVisible) {
            // Tint the sidebar and the title bar above it as one surface.
            painter.fillRect({0, 0, HistoryWidth, bounds.height}, color(CalculatorColor::HistoryBackground));
            const double hairline = 1 / painter.scale();
            painter.fillRect({HistoryWidth - hairline, 0, hairline, bounds.height},
                             color(CalculatorColor::HistoryDivider));
        }
        painter.restore();
    }

    void layout() override
    {
        const double width = geometry().width;
        const double height = std::max(0.0, geometry().height - HeaderHeight);
        header->setGeometry({0, 0, width, HeaderHeight});
        history->setVisible(historyVisible);
        if (Window* window = this->window())
            window->setBackgroundBlur(localRect(), Theme::current().windowRadius);
        if (programmer && programmer->isVisible()) {
            programmer->setGeometry({0, HeaderHeight, width, height});
            return;
        }
        const double sidebar = historyVisible ? CalculatorWindow::HistoryWidth : 0;
        const double calculatorWidth = std::max(0.0, width - sidebar);
        const double keys = std::min(height, Keypad::fittingHeight(calculatorWidth, keypad->columns()));
        const double display = height - keys;
        history->setGeometry({0, HeaderHeight, sidebar, height});
        constexpr double scientificExpressionHeight = 42;
        const double preferredExpressionHeight = keypad->scientificMode() ? scientificExpressionHeight : ExpressionHeight;
        const double operationHeight = expression->hasOperation() ? ExpressionField::OperationHeight : 0;
        const double expressionHeight = std::min(preferredExpressionHeight + operationHeight, display);
        expression->setGeometry({sidebar, HeaderHeight + display - expressionHeight, calculatorWidth, expressionHeight});
        if (conversion && conversion->isVisible())
            conversion->setGeometry({0, HeaderHeight, calculatorWidth, display});
        keypad->setGeometry({sidebar, HeaderHeight + display, calculatorWidth, keys});

    }
};

SizeF CalculatorWindow::size()
{
    return size(false);
}

SizeF CalculatorWindow::size(bool scientific)
{
    return size(scientific, false);
}

SizeF CalculatorWindow::size(bool scientific, bool historyVisible)
{
    const double calculatorWidth = scientific ? ScientificWidth : BasicWidth;
    const double width = calculatorWidth + (historyVisible ? HistoryWidth : 0);
    if (!scientific)
        return {width, BasicHeight};
    constexpr double displayRoom = 82;
    return {width, std::ceil(HeaderHeight + displayRoom + Keypad::fittingHeight(calculatorWidth, 10))};
}

CalculatorWindow::CalculatorWindow()
{
    const SizeF size = CalculatorWindow::size();
    m_window.resize(size);
    m_window.setMinimumSize(size);
    m_window.setMaximumSize(size);
    m_window.setUserResizable(false);
    m_window.setBackgroundColor(Color{0, 0, 0, 0});
    auto root = std::make_unique<Root>();
    m_root = root.get();
    m_window.setContentView(std::move(root));
    m_window.onPointerPressed = [this](PointF position, MouseButton button) {
        if (button == MouseButton::Left && historyVisible() && position.x >= HistoryWidth)
            m_root->history->clearSelection();
    };

    m_root->history->onRecall = [this](size_t index) {
        const auto& entry = m_calculator.history().at(index);
        setScientificMode(entry.scientific);
        if (entry.scientific) {
            setDegrees(entry.degrees);
            m_scientificExpression = entry.expression;
            m_scientificOperation.clear();
            m_scientificResult.reset();
            m_scientificReplaceOnNumber.reset();
        } else {
            m_calculator.recallExpression(entry.expression);
        }
        update();
        m_root->setFocus();
    };
    m_root->history->onCopy = [this](size_t index, bool expression) {
        const auto& entry = m_calculator.history().at(index);
        Clipboard::setText(expression ? entry.expression : entry.result);
    };
    m_root->history->onDelete = [this](size_t index) {
        m_calculator.removeHistoryEntry(index);
        update();
        m_root->setFocus();
    };
    m_root->keypad->onPressed = [this](const std::string& key) { press(key); };
    m_root->actions->mode->onClicked = [this] { openModeMenu(); };
    m_root->actions->history->onClicked = [this] { setHistoryVisible(!m_root->historyVisible); };
    m_root->onKeyPress = [this](const KeyEvent& event) { return keyPress(event); };
    m_root->onKeyRelease = [this](const KeyEvent& event) { return keyRelease(event); };
    // A key let go in another window never comes back as a release here.
    m_window.onActiveChanged = [this] {
        if (!m_window.isActive())
            releaseKeys();
    };
    m_root->setFocus();

    // The main menu's key equivalents.
    m_window.addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });
    m_window.addShortcut(ControlModifier, key::letter('c'), [this] { copy(); });
    m_window.addShortcut(ControlModifier, key::letter('v'), [this] { pasteClipboard(); });
    m_window.addShortcut(ControlModifier, '1', [this] { setScientificMode(false); });
    m_window.addShortcut(ControlModifier, '2', [this] { setScientificMode(true); });
    m_window.addShortcut(ControlModifier, '3', [this] { setConvertMode(); });
    m_window.addShortcut(ControlModifier, '4', [this] { setProgrammerMode(); });
    m_window.addShortcut(ControlModifier, 'h', [this] { setHistoryVisible(!m_root->historyVisible); });

    retranslate();
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });
}

CalculatorWindow::~CalculatorWindow() = default;

const std::string& CalculatorWindow::expression() const
{
    if (programmerMode())
        return m_root->programmer->valueText();
    if (convertMode())
        return m_root->conversion->input();
    return scientificMode() ? m_scientificExpression : m_calculator.expression();
}

ExpressionField* CalculatorWindow::expressionField() const
{
    return m_root->expression;
}

HistoryView* CalculatorWindow::history() const
{
    return m_root->history;
}

Keypad* CalculatorWindow::keypad() const
{
    return m_root->keypad;
}

void CalculatorWindow::press(const std::string& input)
{
    if (programmerMode()) {
        m_root->programmer->press(input);
        return;
    }
    if (convertMode()) {
        m_root->conversion->press(input);
        return;
    }
    if (scientificMode()) {
        const std::string key(m_scientificSecondFunctions ? Keypad::secondaryAction(input) : std::string_view(input));
        if (key == "2nd") {
            m_scientificSecondFunctions = !m_scientificSecondFunctions;
            m_root->keypad->setSecondaryFunctions(m_scientificSecondFunctions);
            m_root->setFocus();
            return;
        }
        if (key == "angle" || key == "mc" || key == "m+" || key == "m-" || key == "mr") {
            if (key == "angle") {
                setDegrees(!m_degrees);
            } else if (key == "mc") {
                m_scientificEvaluator.memoryClear();
            } else if (key == "mr") {
                if (const auto value = m_scientificEvaluator.memoryRecall()) {
                    const auto shown = formatScientific(*value);
                    if (!shown.empty()) {
                        const size_t start = m_scientificReplaceOnNumber
                            .value_or(scientificRecallPosition(m_scientificExpression));
                        m_scientificExpression.replace(start, std::string::npos, shown);
                        m_scientificOperation.clear();
                        m_scientificResult.reset();
                        m_scientificReplaceOnNumber = start;
                    }
                }
            } else if (const auto result = m_scientificEvaluator.evaluate(m_scientificExpression, m_degrees);
                       result.value) {
                if (key == "m+")
                    m_scientificEvaluator.memoryAdd(*result.value);
                else
                    m_scientificEvaluator.memorySubtract(*result.value);
            }
            update();
            m_root->setFocus();
            return;
        }
        if (key == "rand") {
            m_scientificOperation.clear();
            m_scientificResult.reset();
            if (m_scientificReplaceOnNumber) {
                m_scientificExpression.erase(*m_scientificReplaceOnNumber);
            } else if (const auto start = trailingScientificNumber(m_scientificExpression)) {
                m_scientificExpression.erase(*start);
            } else if (!scientificNeedsOperand(m_scientificExpression)) {
                m_scientificExpression += "×";
            }
            // Store the displayed sample itself so equals and history reuse it.
            m_scientificExpression += formatScientific(ScientificEvaluator::random());
            m_scientificReplaceOnNumber.reset();
            update();
            m_root->setFocus();
            return;
        }
        if (key == Calculator::Clear) {
            m_scientificExpression.clear();
            m_scientificOperation.clear();
            m_scientificResult.reset();
            m_scientificReplaceOnNumber.reset();
            update();
            m_root->setFocus();
            return;
        }
        if (key == Calculator::Backspace) {
            m_scientificExpression = Calculator::backspace(m_scientificExpression);
            m_scientificOperation.clear();
            m_scientificResult.reset();
            m_scientificReplaceOnNumber.reset();
            update();
            m_root->setFocus();
            return;
        }
        if (key == "=") {
            const char* error = nullptr;
            if (!m_scientificExpression.empty()) {
                std::string complete = m_scientificExpression;
                const auto opens = std::count(complete.begin(), complete.end(), '(');
                const auto closes = std::count(complete.begin(), complete.end(), ')');
                if (opens > closes) complete.append(size_t(opens - closes), ')');
                const auto result = m_scientificEvaluator.evaluate(complete, m_degrees);
                if (result.value) {
                    const std::string shown = formatScientific(*result.value);
                    if (!shown.empty()) {
                        m_calculator.recordHistory(complete, shown, true, m_degrees);
                        if (complete != shown)
                            m_scientificOperation = std::move(complete);
                        m_scientificResult = result.value;
                        m_scientificExpression = shown;
                        m_scientificReplaceOnNumber = 0;
                    }
                } else {
                    error = tr("Cannot calculate");
                }
            }
            update(error);
            m_root->setFocus();
            return;
        }

        m_scientificOperation.clear();
        m_scientificResult.reset();
        const bool numberKey = key == "." || key == "00" || (key.size() == 1 && key[0] >= '0' && key[0] <= '9');
        if (numberKey) {
            if (m_scientificReplaceOnNumber)
                m_scientificExpression.erase(*m_scientificReplaceOnNumber);
            m_scientificReplaceOnNumber.reset();
            appendScientificNumber(m_scientificExpression, key);
            update();
            m_root->setFocus();
            return;
        }
        m_scientificReplaceOnNumber.reset();

        const auto applyFunction = [&](const std::string& prefix, const std::string& suffix, bool allowPrefix) {
            if (const auto start = scientificOperandStart(m_scientificExpression)) {
                const auto operand = m_scientificExpression.substr(*start);
                m_scientificExpression.replace(*start, std::string::npos, prefix + operand + suffix);
            } else if (allowPrefix && scientificNeedsOperand(m_scientificExpression)) {
                m_scientificExpression += prefix;
            }
        };

        if (key == Calculator::Sign) {
            if (const auto start = scientificOperandStart(m_scientificExpression)) {
                const auto operand = std::string_view(m_scientificExpression).substr(*start);
                if (operand.starts_with("-"))
                    m_scientificExpression.erase(*start, 1);
                else if (operand.starts_with("−"))
                    m_scientificExpression.erase(*start, std::string_view("−").size());
                else if (operand.starts_with("+"))
                    m_scientificExpression.replace(*start, 1, "−");
                else
                    m_scientificExpression.insert(*start, "−");
            }
        } else if (key == "square") {
            applyFunction("pow(", ",2)", false);
        } else if (key == "cube") {
            applyFunction("pow(", ",3)", false);
        } else if (key == "cbrt") {
            applyFunction("cbrt(", ")", true);
        } else if (key == "reciprocal") {
            applyFunction("(1/(", "))", false);
        } else if (key == "factorial") {
            if (scientificOperandStart(m_scientificExpression))
                m_scientificExpression += "!";
        } else if (key == "EE") {
            if (scientificOperandStart(m_scientificExpression))
                m_scientificExpression += "*10^";
        } else if (key == "logbase" || key == "root" || key == "ypowx") {
            const std::string function = key == "logbase" ? "log" : key == "root" ? "root" : "powr";
            applyFunction(function + "(", ",", false);
        } else if (key == "log2" || key == "sqrt" || key == "exp" || key == "ln" || key == "log"
                   || key == "sin" || key == "cos" || key == "tan" || key == "sinh" || key == "cosh" || key == "tanh"
                   || key == "asin" || key == "acos" || key == "atan" || key == "asinh" || key == "acosh" || key == "atanh") {
            applyFunction(key + "(", ")", true);
        } else if (key == "tenpow" || key == "twopow") {
            applyFunction(key == "tenpow" ? "10^(" : "2^(", ")", true);
        } else if (key == "^") {
            m_scientificExpression += "^";
        } else if (key == "pi") {
            m_scientificExpression += "π";
        } else if (key == "e" || key == "(" || key == ")" || key == "+" || key == "−" || key == "×" || key == "÷" || key == "%") {
            const bool afterNumber = !m_scientificExpression.empty()
                && std::isdigit(static_cast<unsigned char>(m_scientificExpression.back()));
            m_scientificExpression += key == "e" && afterNumber ? "*e" : key;
        }
        update();
        m_root->setFocus();
        return;
    }
    m_calculator.press(input);
    const char* error = nullptr;
    if (input == "=") {
        switch (m_calculator.lastResult().error) {
        case Evaluator::Error::DivisionByZero: error = tr("Cannot divide by zero"); break;
        case Evaluator::Error::Overflow: error = tr("Result is too large"); break;
        case Evaluator::Error::Syntax: error = tr("Cannot calculate"); break;
        case Evaluator::Error::None:
        case Evaluator::Error::Empty: break;
        }
    }
    update(error);
    // A click on the keypad keeps the keyboard here.
    m_root->setFocus();
}

void CalculatorWindow::copy()
{
    const auto& text = convertMode() ? m_root->conversion->result() : expression();
    if (!text.empty())
        Clipboard::setText(text);
}

void CalculatorWindow::paste(const std::string& text)
{
    if (text.empty())
        return;
    if (programmerMode()) {
        m_root->programmer->paste(text);
        return;
    }
    constexpr size_t limit = ScientificEvaluator::MaximumExpressionBytes;
    const size_t used = std::min(limit, expression().size());
    if (text.size() > limit - used) {
        update(tr("Expression is too long"));
        return;
    }
    if (scientificMode()) {
        m_scientificExpression += text;
        m_scientificOperation.clear();
        m_scientificResult.reset();
        m_scientificReplaceOnNumber.reset();
        update();
        return;
    }
    for (size_t i = 0; i < text.size();) {
        size_t length = 1;
        const auto lead = static_cast<unsigned char>(text[i]);
        if (lead >= 0xf0)
            length = 4;
        else if (lead >= 0xe0)
            length = 3;
        else if (lead >= 0xc0)
            length = 2;
        const std::string character = text.substr(i, length);
        i += length;
        std::string key;
        if (character.size() == 1 && character[0] >= '0' && character[0] <= '9')
            key = character;
        else if (character == ".")
            key = ".";
        else if (character == "+")
            key = "+";
        else if (character == "-" || character == "−")
            key = "−";
        else if (character == "*" || character == "x" || character == "X" || character == "×")
            key = "×";
        else if (character == "/" || character == "÷")
            key = "÷";
        else if (character == "%")
            key = "%";
        if (key.empty())
            continue;
        if (convertMode())
            m_root->conversion->pasteKey(key);
        else
            m_calculator.press(key);
    }
    if (convertMode())
        m_root->conversion->finishPaste();
    update();
}

void CalculatorWindow::pasteClipboard()
{
    if (!m_pasteSession)
        m_pasteSession = std::make_shared<const int>(0);
    Clipboard::requestText([this, session = std::weak_ptr(m_pasteSession)](std::string text) {
        if (session.lock())
            paste(text);
    });
}

void CalculatorWindow::clearHistory()
{
    m_calculator.clearHistory();
    update();
}

void CalculatorWindow::update(const char* error)
{
    if (programmerMode())
        return;
    if (convertMode()) {
        m_root->conversion->setError(error);
        m_root->keypad->button(Keypad::Clear)->setText(expression().empty() ? "AC" : "C");
        return;
    }
    const std::string& expression = scientificMode() ? m_scientificExpression : m_calculator.expression();
    const auto& operation = scientificMode() ? m_scientificOperation : m_calculator.completedOperation();
    std::optional<Decimal> displayValue;
    if (m_decimalPlaces) {
        if (scientificMode() && m_scientificResult)
            displayValue = Decimal::parse(formatScientific(*m_scientificResult, std::numeric_limits<long double>::max_digits10));
        else if (!scientificMode() && m_calculator.showingResult())
            displayValue = m_calculator.lastResult().value;
    }
    m_root->expression->setText(displayValue ? displayValue->toFixed(*m_decimalPlaces) : expression, true);
    m_root->expression->setOperation(operation);
    m_root->expression->setError(error);
    if (historyVisible() && m_root->history->count() != m_calculator.history().size())
        m_root->history->setEntries(m_calculator.history());
    // History is cleared separately from the display.
    m_root->keypad->button(Keypad::Clear)->setText(expression.empty() ? "AC" : "C");
}

void CalculatorWindow::setScientificMode(bool scientific)
{
    setMode(scientific ? Mode::Scientific : Mode::Basic);
}

void CalculatorWindow::setConvertMode()
{
    setMode(Mode::Convert);
}

void CalculatorWindow::setProgrammerMode()
{
    setMode(Mode::Programmer);
}

void CalculatorWindow::setMode(Mode mode)
{
    if (m_mode == mode)
        return;
    if (supportsHistory() && (mode == Mode::Convert || mode == Mode::Programmer)) {
        m_restoreHistory = historyVisible();
        setHistoryVisible(false);
    }

    releaseKeys();
    m_mode = mode;
    m_pasteSession.reset();
    m_root->keypad->setScientificMode(scientificMode());
    m_root->keypad->setVisible(!programmerMode());
    m_root->keypad->setConvertMode(convertMode());
    m_root->actions->history->setVisible(supportsHistory());
    m_root->expression->setVisible(supportsHistory());

    if (convertMode() && !m_root->conversion) {
        m_root->conversion = m_root->addChild<ConversionView>();
        m_root->conversion->onChanged = [this] {
            update();
            m_root->setFocus();
        };
        auto* category = m_root->keypad->conversionCategory();
        category->setToolTip(tr("Conversion category"));
        category->onClicked = [this, category] { m_root->conversion->openCategoryMenu(category); };
    }
    if (programmerMode() && !m_root->programmer) {
        m_root->programmer = m_root->addChild<ProgrammerView>();
        m_root->programmer->onFocusRequested = [this] { m_root->setFocus(); };
        m_root->programmer->onSizeChanged = [this] {
            if (programmerMode())
                resizeForMode();
        };
    }
    if (m_root->conversion)
        m_root->conversion->setVisible(convertMode());
    if (m_root->programmer)
        m_root->programmer->setVisible(programmerMode());

    if (supportsHistory()) {
        setDegrees(true);
        m_root->keypad->setSecondaryFunctions(m_scientificSecondFunctions);
    }
    if (supportsHistory() && std::exchange(m_restoreHistory, false))
        setHistoryVisible(true);
    else
        resizeForMode();
    update();
    m_root->setFocus();
}

void CalculatorWindow::resizeForMode()
{
    const SizeF windowSize = programmerMode()
        ? SizeF{ProgrammerView::Width, ProgrammerView::Height
                - (m_root->programmer->showsBinary() ? 0 : ProgrammerView::BinaryHeight)}
        : CalculatorWindow::size(scientificMode(), historyVisible());
    m_window.setMinimumSize(windowSize);
    m_window.setMaximumSize(windowSize);
    m_window.resize(windowSize);
    m_root->requestLayout();
}

void CalculatorWindow::setHistoryVisible(bool visible)
{
    if (!supportsHistory() || m_root->historyVisible == visible) return;
    m_root->historyVisible = visible;
    m_root->actions->history->setActive(visible);
    if (visible)
        m_root->history->setEntries(m_calculator.history());
    else
        m_root->history->setEntries({});
    m_root->requestPaint();
    resizeForMode();
}

void CalculatorWindow::setDecimalPlaces(std::optional<int> places)
{
    if (places && (*places < 0 || *places > 15))
        return;
    m_decimalPlaces = places;
    update();
}

void CalculatorWindow::setDegrees(bool degrees)
{
    m_degrees = degrees;
    m_root->keypad->setDegrees(degrees);
    m_root->expression->setRadiansIndicator(scientificMode() && !degrees);
}

bool CalculatorWindow::historyVisible() const
{
    return m_root->historyVisible;
}

Window* CalculatorWindow::openModeMenu()
{
    if (!m_modeMenu) {
        m_modeMenu = std::make_unique<Menu>();
        m_modeMenu->setMinimumWidth(128);
        const size_t basicMode = m_modeMenu->addItem(tr("Basic"), [this] { setScientificMode(false); });
        const size_t scientificMode = m_modeMenu->addItem(tr("Scientific"), [this] { setScientificMode(true); });
        const size_t programmer = m_modeMenu->addItem(tr("Programmer"), [this] { setProgrammerMode(); });
        m_modeMenu->addSeparator();
        const size_t convert = m_modeMenu->addItem(tr("Convert"), [this] { setConvertMode(); });
        m_modeMenu->onClosed = [this] { m_root->actions->mode->setActive(false); };
        m_modeMenu->onAboutToShow = [this, basicMode, scientificMode, programmer, convert] {
            m_modeMenu->setItemChecked(basicMode, m_mode == Mode::Basic);
            m_modeMenu->setItemChecked(scientificMode, this->scientificMode());
            m_modeMenu->setItemChecked(convert, convertMode());
            m_modeMenu->setItemChecked(programmer, programmerMode());
        };
    }
    auto* trigger = m_root->actions->mode;
    const double menuWidth = m_modeMenu->implicitSize(&m_window).width;
    const RectF anchor = trigger->localRect();
    m_modeMenu->popupFor(trigger, 4, RectF{anchor.right() - menuWidth, anchor.y, menuWidth, anchor.height});
    trigger->setActive(m_modeMenu->isOpen());
    return m_modeMenu->window();
}

void CalculatorWindow::closeModeMenu()
{
    if (m_modeMenu)
        m_modeMenu->close();
}

// The physical key when known, so the release finds the press under any layout or modifier.
static uint64_t heldKeyId(const KeyEvent& event)
{
    return event.keycode ? event.keycode : (uint64_t(1) << 32) | event.key;
}

bool CalculatorWindow::keyPress(const KeyEvent& event)
{
    const uint64_t id = heldKeyId(event);
    if (event.repeat) {
        // Only a held backspace repeats; the other keys count once.
        const auto held = m_heldKeys.find(id);
        if (held == m_heldKeys.end())
            return false;
        if (held->second == Keypad::Backspace)
            press(held->second);
        return true;
    }
    std::string key = keypadKey(event);
    if (programmerMode()) {
        if (!(event.modifiers & (ControlModifier | AltModifier | SuperModifier)) && event.text.size() == 1) {
            const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(event.text.front())));
            if (upper >= 'A' && upper <= 'F')
                key.assign(1, upper);
            else if (event.text == "%")
                key = "mod";
        }
        if (!m_root->programmer->acceptsKey(key))
            return false;
        m_heldKeys[id] = key;
        press(key);
        return true;
    }
    KeypadButton* button = key.empty() ? nullptr : m_root->keypad->button(key);
    if ((!button || !button->isVisible()) && key != Keypad::Backspace)
        return false;
    m_heldKeys[id] = key;
    if (button)
        button->setKeyDown(true);
    press(key);
    return true;
}

bool CalculatorWindow::keyRelease(const KeyEvent& event)
{
    const auto held = m_heldKeys.find(heldKeyId(event));
    if (held == m_heldKeys.end())
        return false;
    const std::string key = held->second;
    m_heldKeys.erase(held);
    // Another keyboard key may still hold the same button, as Return and the keypad's Enter do.
    for (const auto& [id, other] : m_heldKeys) {
        if (other == key)
            return true;
    }
    if (KeypadButton* button = m_root->keypad->button(key))
        button->setKeyDown(false);
    return true;
}

void CalculatorWindow::releaseKeys()
{
    for (const auto& [id, key] : m_heldKeys)
        if (KeypadButton* button = m_root->keypad->button(key))
            button->setKeyDown(false);
    m_heldKeys.clear();
}

void CalculatorWindow::buildMainMenu()
{
    m_window.setMainMenu(nullptr);
    m_mainMenu = std::make_unique<Menu>();

    Menu* application = m_mainMenu->addSubmenu(tr("Calculator Next"));
    application->setRole(MenuRole::Application);
    application->addItem(tr("About Calculator Next"), [this] { openAbout(); });
    application->addSeparator();
    application->addItem(tr("Hide Calculator Next"), [this] { m_window.hideApplication(); });
    application->addSeparator();
    const size_t quit = application->addItem(tr("Quit Calculator Next"), [] { Application::instance()->quit(); });
    application->setItemKeyEquivalent(quit, "q", ControlModifier);

    Menu* edit = m_mainMenu->addSubmenu(tr("Edit"));
    const size_t copyRow = edit->addItem(tr("Copy"), [this] { copy(); });
    edit->setItemKeyEquivalent(copyRow, "c", ControlModifier);
    const size_t pasteRow = edit->addItem(tr("Paste"), [this] { pasteClipboard(); });
    edit->setItemKeyEquivalent(pasteRow, "v", ControlModifier);
    edit->addSeparator();
    const size_t clearRow = edit->addItem(tr("Clear History"), [this] { clearHistory(); });
    edit->onAboutToShow = [this, edit, copyRow, pasteRow, clearRow] {
        edit->setItemEnabled(copyRow, !(convertMode() ? m_root->conversion->result() : expression()).empty());
        edit->setItemEnabled(pasteRow, Clipboard::hasText());
        edit->setItemEnabled(clearRow, !m_calculator.history().empty());
    };

    Menu* view = m_mainMenu->addSubmenu(tr("View"));
    const size_t basic = view->addItem(tr("Basic"), [this] { setScientificMode(false); }, "Ctrl+1");
    const size_t scientific = view->addItem(tr("Scientific"), [this] { setScientificMode(true); }, "Ctrl+2");
    const size_t programmer = view->addItem(tr("Programmer"), [this] { setProgrammerMode(); }, "Ctrl+4");
    const size_t convert = view->addItem(tr("Convert"), [this] { setConvertMode(); }, "Ctrl+3");
    view->addSeparator();
    const size_t history = view->addItem(tr("Show History"), [this] { setHistoryVisible(!historyVisible()); }, "Ctrl+H");
    view->addSeparator();
    const size_t degrees = view->addItem(tr("Degrees"), [this] { setDegrees(true); });
    const size_t radians = view->addItem(tr("Radians"), [this] { setDegrees(false); });
    Menu* decimals = view->addSubmenu(tr("Decimal Places"));
    const size_t automatic = decimals->addItem(tr("Automatic"), [this] { setDecimalPlaces(std::nullopt); });
    for (int places = 0; places <= 15; ++places)
        decimals->addItem(std::to_string(places), [this, places] { setDecimalPlaces(places); });
    decimals->onAboutToShow = [this, decimals, automatic] {
        decimals->setItemChecked(automatic, !m_decimalPlaces);
        for (int places = 0; places <= 15; ++places)
            decimals->setItemChecked(automatic + 1 + places, m_decimalPlaces == places);
    };
    view->onAboutToShow = [this, view, basic, scientific, programmer, convert, history, degrees, radians] {
        view->setItemEnabled(radians + 1, supportsHistory());
        view->setItemChecked(basic, m_mode == Mode::Basic);
        view->setItemChecked(scientific, scientificMode());
        view->setItemChecked(convert, convertMode());
        view->setItemChecked(programmer, programmerMode());
        view->setItemEnabled(history, supportsHistory());
        view->setItemText(history, historyVisible() ? tr("Hide History") : tr("Show History"));
        view->setItemEnabled(degrees, scientificMode());
        view->setItemEnabled(radians, scientificMode());
        view->setItemChecked(degrees, scientificMode() && m_degrees);
        view->setItemChecked(radians, scientificMode() && !m_degrees);
    };

    Menu* windowMenu = m_mainMenu->addSubmenu(tr("Window"));
    windowMenu->setRole(MenuRole::Windows);
    windowMenu->addItem(tr("Minimize"), [this] { m_window.minimize(); });

    m_window.setMainMenu(m_mainMenu.get());
}

void CalculatorWindow::openAbout()
{
    if (!m_about) {
        m_about = std::make_unique<AboutDialog>(&m_window);
        m_about->setName(tr("Calculator Next"));
        m_about->setDescription(tr("A native Cutefish calculator preview"));
        m_about->setIconSource("accessories-calculator");
    }
    m_about->show();
}

// The menu and an open About dialog are made again in the new language.
void CalculatorWindow::retranslate()
{
    m_window.setTitle(tr("Calculator Next"));
    update();
    buildMainMenu();
    const bool about = m_about && m_about->isShown();
    m_about.reset();
    if (about)
        openAbout();
}

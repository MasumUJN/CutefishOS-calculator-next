// SPDX-License-Identifier: BSD-3-Clause

#include "programmerview.h"

#include "calculator.h"
#include "colors.h"
#include "keypad.h"

#include "base/i18n.h"
#include "base/strings.h"
#include "ui/animation.h"
#include "ui/button.h"
#include "ui/combo_box.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <memory>
#include <type_traits>
#include <utility>

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace {
using Engine = ProgrammerEngine;
using Base = Engine::Base;
using Width = Engine::Width;
using Op = Engine::Operation;
using Kind = Engine::TokenKind;
using Plate = KeypadButton::Kind;

constexpr std::array bases = {Base::Octal, Base::Decimal, Base::Hexadecimal};
constexpr std::array widths = {Width::Bits8, Width::Bits16, Width::Bits32, Width::Bits64};
constexpr size_t keyColumns = 7;
constexpr size_t maxTokens = 256;
constexpr double toolbarRadius = 8;

struct Key {
    std::string_view id;
    const char* text;
    Plate plate = Plate::Operator;
    Kind kind = Kind::Number;
    Op op = Op::Add;
    uint64_t argument = 0;
    const char* help = nullptr;
};

constexpr Key keys[] = {
    {Calculator::Backspace,"",Plate::Utility}, {"(","(",Plate::Operator,Kind::Open},
    {")",")",Plate::Operator,Kind::Close}, {"D","D",Plate::Digit}, {"E","E",Plate::Digit},
    {"F","F",Plate::Digit}, {Calculator::Clear,"AC",Plate::Utility},

    {"AND","AND",Plate::Operator,Kind::Infix,Op::And}, {"OR","OR",Plate::Operator,Kind::Infix,Op::Or},
    {"XOR","XOR",Plate::Operator,Kind::Infix,Op::Xor}, {"A","A",Plate::Digit}, {"B","B",Plate::Digit},
    {"C","C",Plate::Digit}, {"÷","÷",Plate::Accent,Kind::Infix,Op::Divide,0,"Integer division"},

    {"NOR","NOR",Plate::Operator,Kind::Infix,Op::Nor},
    {"<<","<<",Plate::Operator,Kind::Postfix,Op::ShiftLeft,1,"Shift left by one bit"},
    {">>",">>",Plate::Operator,Kind::Postfix,Op::ShiftRight,1,"Shift right by one bit"},
    {"7","7",Plate::Digit}, {"8","8",Plate::Digit}, {"9","9",Plate::Digit},
    {"×","×",Plate::Accent,Kind::Infix,Op::Multiply},

    {"NOT","NOT",Plate::Operator,Kind::Postfix,Op::Not},
    {"X<<Y","X<<Y",Plate::Operator,Kind::Infix,Op::ShiftLeft,0,"Shift left by the second operand"},
    {"X>>Y","X>>Y",Plate::Operator,Kind::Infix,Op::ShiftRight,0,"Shift right by the second operand"},
    {"4","4",Plate::Digit}, {"5","5",Plate::Digit}, {"6","6",Plate::Digit},
    {"−","−",Plate::Accent,Kind::Infix,Op::Subtract},

    {Calculator::Sign,"NEG",Plate::Operator,Kind::Postfix,Op::Negate,0,"Two’s-complement negation"},
    {"ROL","RoL",Plate::Operator,Kind::Postfix,Op::RotateLeft,1,"Rotate left by one bit"},
    {"ROR","RoR",Plate::Operator,Kind::Postfix,Op::RotateRight,1,"Rotate right by one bit"},
    {"1","1",Plate::Digit}, {"2","2",Plate::Digit}, {"3","3",Plate::Digit},
    {"+","+",Plate::Accent,Kind::Infix,Op::Add},

    {"mod","mod",Plate::Operator,Kind::Infix,Op::Modulo,0,"Integer remainder"},
    {"FLIP8","flip₈",Plate::Operator,Kind::Postfix,Op::ReverseBytes,0,"Reverse byte order"},
    {"FLIP16","flip₁₆",Plate::Operator,Kind::Postfix,Op::ReverseWords,0,"Reverse the order of 16-bit words"},
    {"FF","FF",Plate::Digit}, {"0","0",Plate::Digit}, {"00","00",Plate::Digit}, {"=","=",Plate::Accent},
};
static_assert(std::size(keys) == keyColumns * 6);

const Key* findKey(std::string_view id)
{
    const auto found = std::find_if(std::begin(keys), std::end(keys), [id](const Key& key) { return key.id == id; });
    return found == std::end(keys) ? nullptr : found;
}

std::string_view operationName(const Engine::Token& token)
{
    for (const Key& key : keys) {
        if (key.kind == token.kind && key.op == token.op)
            return key.text;
    }
    return {};
}

struct CharacterPreview {
    std::string code;
    std::string glyph;
};

CharacterPreview characterPreview(uint64_t value, bool ascii)
{
    if (value > (ascii ? 0x7fU : 0x10ffffU) || !Engine::isUnicodeScalar(static_cast<uint32_t>(value)))
        return {tr("Out of range"), {}};
    constexpr const char* controlNames[] = {
        "NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "BEL",
        "BS", "TAB", "LF", "VT", "FF", "CR", "SO", "SI",
        "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB",
        "CAN", "EM", "SUB", "ESC", "FS", "GS", "RS", "US"
    };
    Engine code;
    code.setValue(value);
    std::string hex = code.format(Base::Hexadecimal);
    hex.insert(0, std::max<size_t>(4, hex.size()) - hex.size(), '0');
    std::string result = "U+" + hex;
    if (value < 32)
        return {result + "  " + controlNames[value], {}};
    if (value == 32)
        return {result + "  " + tr("Space"), {}};
    if (value == 127)
        return {result + "  DEL", {}};
    // Avoid inserting invisible formatting and bidirectional controls into the label.
    if ((value >= 0x80 && value <= 0x9f) || (value >= 0x200b && value <= 0x200f)
        || (value >= 0x2028 && value <= 0x202e) || (value >= 0x2060 && value <= 0x206f) || value == 0xfeff)
        return {std::move(result), {}};
    std::string glyph;
    cutefish::base::strings::appendUtf8(glyph, static_cast<char32_t>(value));
    return {std::move(result), std::move(glyph)};
}

// Keep the Toolkit's input and popup behavior while sharing the selector track.
template <typename Control>
class ToolbarControl final : public Control
{
public:
    using Control::Control;

protected:
    void paint(Painter& painter) override
    {
        bool focused = this->hasVisibleFocus();
        if constexpr (std::is_same_v<Control, ComboBox>)
            focused = focused || this->isMenuOpen();

        const auto fill = m_pressed ? CalculatorColor::OperatorKeyPressed : CalculatorColor::OperatorKey;
        painter.drawRoundedRect(this->localRect(), {toolbarRadius, 0, Corners::Circular}, color(fill),
                                1 / painter.scale(),
                                focused ? color(ColorId::ButtonFocusRing) : Color{0, 0, 0, 0});
    }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left)
            m_pressed = true;
        Control::pointerPress(event);
    }

    void pointerRelease(const PointerEvent& event) override
    {
        m_pressed = false;
        Control::pointerRelease(event);
    }

private:
    bool m_pressed = false;
};

}

class ProgrammerView::ChoiceStrip final : public View
{
public:
    Button* addChoice(std::string text)
    {
        auto* button = addChild<Segment>(std::move(text));
        m_segments.push_back(button);
        return button;
    }

    void setSelected(int index)
    {
        if (m_selected == index)
            return;
        const int previous = std::exchange(m_selected, index);
        for (size_t i = 0; i < m_segments.size(); ++i)
            m_segments[i]->setSelected(int(i) == index);

        // The Toolkit schedules frames only while the accent moves.
        if (previous < 0 || index < 0 || !window()) {
            if (m_slide)
                m_slide->stop();
            m_position = index;
            requestPaint();
            return;
        }
        if (!m_slide) {
            m_slide = std::make_unique<Animation>(window());
            m_slide->setDuration(std::chrono::milliseconds(140));
            m_slide->setEasing(Animation::Easing::OutCubic);
        }
        m_slide->onUpdate = [this, start = m_position, index](double progress) {
            m_position = std::lerp(start, double(index), progress);
            requestPaint();
        };
        m_slide->start();
    }

protected:
    void layout() override
    {
        const double width = localRect().width / m_segments.size();
        for (size_t i = 0; i < m_segments.size(); ++i)
            m_segments[i]->setGeometry({i * width, 0, width, localRect().height});
    }

    void paint(Painter& painter) override
    {
        const RectF bounds = localRect();
        painter.fillRoundedRect(bounds, toolbarRadius, color(CalculatorColor::OperatorKey));
        const double width = bounds.width / m_segments.size();
        for (size_t i = 1; i < m_segments.size(); ++i)
            painter.drawVerticalLine(i * width, 7, bounds.height - 14, color(ColorId::HeaderSeparator));
        if (m_selected >= 0) {
            const RectF plate{m_position * width, 0, width, bounds.height};
            painter.fillRoundedRect(plate.adjusted(2, 2, -2, -2), toolbarRadius - 2, color(ColorId::Highlight));
        }
    }

private:
    class Segment final : public Button
    {
    public:
        explicit Segment(std::string text)
            : Button(), m_caption(addChild<Label>(std::move(text)))
        {
            m_caption->setTextAlignment(Label::TextAlignment::Center);
            m_caption->setVerticallyCentered(true);
        }

        void setSelected(bool selected)
        {
            m_caption->setColor(selected ? ColorId::HighlightedText : ColorId::Text);
        }

    protected:
        void layout() override { m_caption->setGeometry(localRect()); }
        void paint(Painter& painter) override
        {
            if (hasVisibleFocus())
                painter.drawRoundedRect(localRect().adjusted(3, 3, -3, -3), {5, 0, themeCorners()},
                                        Color{0, 0, 0, 0}, 1 / painter.scale(),
                                        color(ColorId::Text).withAlpha(0.55));
        }

    private:
        Label* m_caption;
    };

    std::vector<Segment*> m_segments;
    std::unique_ptr<Animation> m_slide;
    int m_selected = -1;
    double m_position = -1;
};

class ProgrammerView::BitGrid final : public View
{
public:
    BitGrid()
    {
        setName("programmer-bits");
        for (unsigned i = 0; i < m_cells.size(); ++i) {
            Cell* cell = addChild<Cell>();
            cell->setName("bit:" + std::to_string(63 - i));
            cell->setToolTip(std::string(tr("Toggle bit")) + " " + std::to_string(63 - i));
            cell->onToggle = [this, i] { onToggle(63 - i); };
            m_cells[i] = cell;
        }
        for (unsigned i = 0; i < m_groupLabels.size(); ++i) {
            auto* label = addChild<Label>(std::to_string(63 - 4 * i) + "–" + std::to_string(60 - 4 * i));
            label->setName("bit-group:" + std::to_string(i));
            label->setFontSize(10);
            label->setColor(CalculatorColor::SecondaryText);
            m_groupLabels[i] = label;
        }
    }

    void setValue(uint64_t value, unsigned bits)
    {
        if (m_previousValue == value && m_previousWidth == bits)
            return;
        m_previousValue = value;
        m_previousWidth = bits;
        for (unsigned i = 0; i < m_cells.size(); ++i) {
            const unsigned index = 63 - i;
            auto* cell = m_cells[i];
            cell->setEnabled(index < bits);
            cell->setText(value & (uint64_t{1} << index) ? "1" : "0");
            if (index >= bits)
                cell->setColor(ColorId::DisabledText);
            else if (value & (uint64_t{1} << index))
                cell->setColor(ColorId::Text);
            else
                cell->setColor(CalculatorColor::SecondaryText);
        }
    }
    std::function<void(unsigned)> onToggle;

protected:
    void layout() override
    {
        const double groupWidth = geometry().width / groupsPerRow;
        for (unsigned group = 0; group < m_groupLabels.size(); ++group) {
            const double x = (group % groupsPerRow) * groupWidth;
            const double y = (group / groupsPerRow) * 42;
            const double bitWidth = (groupWidth - 10) / bitsPerGroup;
            m_groupLabels[group]->setGeometry({x + 5, y, groupWidth - 10, 14});
            for (unsigned i = 0; i < bitsPerGroup; ++i)
                m_cells[group * bitsPerGroup + i]->setGeometry({x + 5 + i * bitWidth, y + 15, bitWidth, 23});
        }
    }

    void paint(Painter& painter) override
    {
        const double groupWidth = geometry().width / groupsPerRow;
        for (unsigned group = 0; group < m_groupLabels.size(); ++group)
            painter.fillRoundedRect({(group % groupsPerRow) * groupWidth + 2, (group / groupsPerRow) * 42.0, groupWidth - 4, 39},
                                    6, color(CalculatorColor::HistoryBackground));
    }

private:
    class Cell final : public Label
    {
    public:
        Cell()
        {
            setFontSize(13);
            setFontFeatures({{"tnum", 1}});
            setTextAlignment(TextAlignment::Center);
            setVerticallyCentered(true);
        }
        bool acceptsPointer() const override { return isEnabled(); }
        bool acceptsFocus() const override { return isEnabled(); }
        std::function<void()> onToggle;

    protected:
        void pointerPress(const PointerEvent& event) override
        {
            if (event.button == MouseButton::Left)
                m_pressed = true;
        }
        void pointerRelease(const PointerEvent& event) override
        {
            if (std::exchange(m_pressed, false) && isEnabled() && localRect().contains(event.position))
                onToggle();
        }
        bool keyPress(const KeyEvent& event) override
        {
            if (event.key != key::Space && event.key != key::Return)
                return false;
            if (!event.repeat && isEnabled())
                onToggle();
            return true;
        }
        void pointerEnter() override { m_hovered = true; requestPaint(); }
        void pointerLeave() override { m_hovered = false; requestPaint(); }
        void paint(Painter& painter) override
        {
            if (isEnabled() && (hasVisibleFocus() || m_hovered))
                painter.fillRoundedRect(localRect(), 4, color(CalculatorColor::HistorySelected));
            Label::paint(painter);
        }

    private:
        bool m_pressed = false;
        bool m_hovered = false;
    };

    std::optional<uint64_t> m_previousValue;
    unsigned m_previousWidth = 0;
    std::array<Cell*, 64> m_cells{};
    static constexpr unsigned bitsPerGroup = 4;
    static constexpr unsigned groupsPerRow = 8;
    std::array<Label*, 64 / bitsPerGroup> m_groupLabels{};
};

ProgrammerView::ProgrammerView()
    : m_expression(addChild<Label>())
    , m_display(addChild<Label>())
    , m_radix(addChild<Label>())
    , m_character(addChild<Label>())
    , m_characterGlyph(addChild<Label>())
    , m_baseChoices(addChild<ChoiceStrip>())
    , m_characterChoices(addChild<ChoiceStrip>())
    , m_widthPicker(addChild<ToolbarControl<ComboBox>>(std::vector<std::string>{"8-bit", "16-bit", "32-bit", "64-bit"}))
    , m_binaryToggle(addChild<ToolbarControl<Button>>())
    , m_bits(addChild<BitGrid>())
{
    setName("programmer");
    m_expression->setName("programmer-expression");
    m_display->setName("programmer-value");
    m_radix->setName("programmer-radix");
    m_character->setName("programmer-character");
    m_characterGlyph->setName("programmer-character-glyph");
    for (auto* label : {m_expression, m_display, m_radix, m_character, m_characterGlyph}) {
        label->setElide(Label::Elide::Middle);
        label->setVerticallyCentered(true);
        label->setFontFeatures({{"tnum", 1}});
    }
    m_expression->setTextAlignment(Label::TextAlignment::Right);
    m_display->setTextAlignment(Label::TextAlignment::Right);
    m_radix->setTextAlignment(Label::TextAlignment::Center);
    m_expression->setFontSize(15);
    m_expression->setColor(CalculatorColor::SecondaryText);
    m_display->setFontSize(34);
    m_radix->setFontSize(13);
    m_radix->setColor(CalculatorColor::SecondaryText);
    m_character->setFontSize(13);
    m_character->setColor(CalculatorColor::SecondaryText);
    m_characterGlyph->setFontSize(26);
    m_characterGlyph->setTextAlignment(Label::TextAlignment::Center);
    m_baseChoices->setName("programmer-base-choices");
    m_characterChoices->setName("programmer-character-choices");
    constexpr std::array baseNames = {"Octal", "Decimal", "Hexadecimal"};
    for (size_t i = 0; i < bases.size(); ++i) {
        const auto base = bases[i];
        const auto number = std::to_string(static_cast<unsigned>(base));
        auto* button = m_baseChoices->addChoice(number);
        button->setName("programmer-base:" + number);
        button->setToolTip(tr(baseNames[i]));
        button->onClicked = [this, base] {
            m_base = base;
            refresh();
        };
    }
    constexpr std::array tables = {CharacterTable::Ascii, CharacterTable::Unicode};
    constexpr std::array tableNames = {"ASCII", "Unicode"};
    for (size_t i = 0; i < tables.size(); ++i) {
        auto* button = m_characterChoices->addChoice(tableNames[i]);
        button->setName(std::string("programmer-table:") + tableNames[i]);
        button->setToolTip(tr("Toggle character lookup"));
        button->onClicked = [this, table = tables[i]] {
            m_characterTable = m_characterTable == table ? CharacterTable::Off : table;
            requestLayout();
            refresh();
        };
    }
    m_widthPicker->setName("programmer-width");
    m_widthPicker->setToolTip(tr("Word size"));
    m_widthPicker->setCurrentIndex(3);
    m_widthPicker->onActivated = [this](int index) { setWidth(widths[index]); };
    m_binaryToggle->setName("programmer-binary-toggle");
    m_binaryToggle->onClicked = [this] { toggleBinary(); };
    m_bits->onToggle = [this](unsigned bit) {
        const uint64_t value = previewValue() ^ (uint64_t{1} << bit);
        m_input.clear();
        m_error = nullptr;
        putValue(value, false);
        refresh();
    };

    for (const Key& spec : keys) {
        const bool useSharedGlyph = spec.plate == Plate::Accent || spec.id == Calculator::Backspace;
        const auto glyph = useSharedGlyph ? Keypad::keyGlyph(spec.id) : std::string{};
        const bool isFlip = spec.id == "FLIP8" || spec.id == "FLIP16";
        // The seven-column keypad has shorter keys. Keep arithmetic
        // glyphs at the same optical size as in Basic mode.
        const double minimumGlyphSize = spec.plate == Plate::Accent ? 16 : 0;
        auto* key = addChild<KeypadButton>(spec.text, spec.plate, glyph, !isFlip, minimumGlyphSize);
        if (isFlip)
            key->setScientificStyle(true);
        key->setName("programmer-key:" + std::string(spec.id));
        if (spec.help)
            key->setToolTip(tr(spec.help));
        key->onClicked = [this, id = spec.id] { press(id); };
        m_keys.push_back(key);
    }
    refresh();
}

bool ProgrammerView::needsOperand() const
{
    return m_input.empty() || m_input.back().kind == Kind::Open || m_input.back().kind == Kind::Infix;
}

bool ProgrammerView::acceptsKey(std::string_view id) const
{
    if (id.empty())
        return false;
    const Key* spec = findKey(id);
    return spec && (spec->plate != Plate::Digit
        || std::all_of(id.begin(), id.end(), [this](char c) { return m_value.validDigit(c, m_base); }));
}

uint64_t ProgrammerView::previewValue() const
{
    const auto result = Engine::evaluate(m_input, m_value.width());
    if (result.error == Engine::Error::None)
        return result.value;
    for (auto it = m_input.rbegin(); it != m_input.rend(); ++it) {
        if (it->kind == Kind::Number)
            return it->value;
    }
    return 0;
}

std::string ProgrammerView::format(uint64_t value) const
{
    Engine engine(m_value.width());
    engine.setValue(value);
    return engine.format(m_base);
}

void ProgrammerView::putValue(uint64_t value, bool extend)
{
    if (m_afterEquals) {
        m_input.clear();
        m_afterEquals = false;
    }
    m_value.setValue(value);
    if (!m_input.empty() && m_input.back().kind == Kind::Number)
        m_input.back().value = m_value.value();
    else if (needsOperand() && m_input.size() < maxTokens)
        m_input.push_back({Kind::Number, m_value.value()});
    else
        return;
    m_completed.clear();
    m_repeat.reset();
    m_extending = extend;
}

void ProgrammerView::equals()
{
    if (m_input.empty())
        return;
    auto complete = m_input;
    if (m_afterEquals && m_repeat) {
        complete.push_back(*m_repeat);
        complete.push_back({Kind::Number, m_repeat->value});
    }
    int open = 0;
    for (const auto& token : complete) {
        if (token.kind == Kind::Open) ++open;
        if (token.kind == Kind::Close) --open;
    }
    if (open > 0 && !needsOperand() && complete.size() + static_cast<size_t>(open) <= maxTokens)
        complete.insert(complete.end(), static_cast<size_t>(open), Token{Kind::Close});
    const auto result = Engine::evaluate(complete, m_value.width());
    if (result.error != Engine::Error::None) {
        m_error = result.error == Engine::Error::DivideByZero ? tr("Cannot divide by zero") : tr("Incomplete expression");
        return;
    }
    if (complete.size() > 1)
        m_completed = std::move(complete);
    m_repeat = result.repeat;
    m_input.assign(1, Token{Kind::Number, result.value});
    m_afterEquals = true;
    m_extending = false;
}

void ProgrammerView::press(std::string_view id)
{
    if (!acceptsKey(id))
        return;
    m_error = nullptr;
    const Key& spec = *findKey(id);
    if (id == Calculator::Clear) {
        m_input.clear();
        m_completed.clear();
        m_repeat.reset();
        m_extending = m_afterEquals = false;
    } else if (id == "=") {
        equals();
    } else if (id == Calculator::Backspace) {
        if (!m_input.empty() && m_input.back().kind == Kind::Number) {
            auto digits = format(m_input.back().value);
            digits.pop_back();
            if (m_value.parse(digits, m_base))
                m_input.back().value = m_value.value();
            else
                m_input.pop_back();
        } else if (!m_input.empty()) {
            m_input.pop_back();
        }
        m_extending = !m_input.empty() && m_input.back().kind == Kind::Number;
        m_afterEquals = false;
        m_completed.clear();
        m_repeat.reset();
    } else if (spec.plate == Plate::Digit) {
        if (needsOperand() || m_input.back().kind == Kind::Number) {
            uint64_t value = m_extending && !needsOperand() ? m_input.back().value : 0;
            for (char c : id) {
                const unsigned digit = c >= 'A' ? c - 'A' + 10 : c - '0';
                value = value * static_cast<unsigned>(m_base) + digit;
            }
            putValue(value, true);
        }
    } else {
        if (m_afterEquals && spec.kind == Kind::Open)
            m_input.clear();
        m_completed.clear();
        m_repeat.reset();
        m_afterEquals = m_extending = false;
        if (m_input.size() < maxTokens) {
            if (spec.kind == Kind::Infix) {
                if (m_input.empty())
                    m_input.push_back({Kind::Number});
                if (m_input.back().kind == Kind::Infix)
                    m_input.back().op = spec.op;
                else if (!needsOperand())
                    m_input.push_back({Kind::Infix, 0, spec.op});
            } else if (spec.kind == Kind::Open && needsOperand()) {
                m_input.push_back({Kind::Open});
            } else if (spec.kind == Kind::Close && !needsOperand()) {
                int unmatched = 0;
                for (const auto& token : m_input)
                    unmatched += (token.kind == Kind::Open) - (token.kind == Kind::Close);
                if (unmatched > 0)
                    m_input.push_back({Kind::Close});
            } else if (spec.kind == Kind::Postfix && !needsOperand()) {
                m_input.push_back({Kind::Postfix, spec.argument, spec.op});
            }
        }
    }
    refresh();
}

void ProgrammerView::paste(std::string_view value)
{
    Base base = m_base;
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())))
        value.remove_prefix(1);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())))
        value.remove_suffix(1);
    const bool negative = value.starts_with('-') || value.starts_with("−");
    if (negative)
        value.remove_prefix(value.starts_with('-') ? 1 : std::string_view("−").size());
    if (value.size() > 2 && (value.starts_with("0x") || value.starts_with("0X"))) {
        base = Base::Hexadecimal;
        value.remove_prefix(2);
    } else if (value.size() > 2 && (value.starts_with("0b") || value.starts_with("0B"))
               && value.substr(2).find_first_not_of("01 ") == std::string_view::npos) {
        base = Base::Binary;
        value.remove_prefix(2);
    } else if (value.size() > 2 && (value.starts_with("0o") || value.starts_with("0O"))) {
        base = Base::Octal;
        value.remove_prefix(2);
    }
    if (value.size() > 128 || !m_value.parse(value, base)) {
        m_error = tr("Expected an integer in the selected base");
    } else {
        const uint64_t number = negative ? uint64_t{0} - m_value.value() : m_value.value();
        m_error = nullptr;
        putValue(number, false);
    }
    refresh();
}

void ProgrammerView::setWidth(Engine::Width width)
{
    m_value.setWidth(width);
    for (auto& token : m_input) {
        if (token.kind == Kind::Number) {
            m_value.setValue(token.value);
            token.value = m_value.value();
        }
    }
    // The old expression was evaluated at a different width.
    m_completed.clear();
    m_repeat.reset();
    m_extending = false;
    m_error = nullptr;
    refresh();
}

void ProgrammerView::toggleBinary()
{
    m_binaryVisible = !m_binaryVisible;
    m_bits->setVisible(m_binaryVisible);
    if (onSizeChanged)
        onSizeChanged();
    refresh();
}

void ProgrammerView::refresh()
{
    const uint64_t value = previewValue();
    m_valueText = format(value);
    const auto& expression = m_completed.empty() ? m_input : m_completed;
    std::string text;
    if ((!m_afterEquals && m_input.size() > 1) || !m_completed.empty()) {
        for (const auto& token : expression) {
            switch (token.kind) {
            case Kind::Number: text += format(token.value); break;
            case Kind::Open: text += '('; break;
            case Kind::Close: text += ')'; break;
            case Kind::Infix: text += " "; text += operationName(token); text += ' '; break;
            case Kind::Postfix: text += " · "; text += operationName(token); break;
            }
        }
    }
    m_expression->setText(m_error ? m_error : text);
    m_expression->setColor(m_error ? CalculatorColor::ErrorText : CalculatorColor::SecondaryText);
    m_display->setText(m_valueText);
    m_radix->setText(std::to_string(static_cast<unsigned>(m_base)));
    const auto character = m_characterTable == CharacterTable::Off
        ? CharacterPreview{} : characterPreview(value, m_characterTable == CharacterTable::Ascii);
    m_character->setText(character.code);
    m_character->setToolTip(character.code);
    m_characterGlyph->setText(character.glyph);
    m_characterGlyph->setVisible(!character.glyph.empty());
    const auto base = std::find(bases.begin(), bases.end(), m_base);
    m_baseChoices->setSelected(int(base - bases.begin()));
    m_characterChoices->setSelected(static_cast<int>(m_characterTable) - 1);
    m_bits->setValue(value, static_cast<unsigned>(m_value.width()));
    m_binaryToggle->setText(m_binaryVisible ? tr("Hide Binary") : tr("Show Binary"));
    for (size_t i = 0; i < m_keys.size(); ++i) {
        auto* key = m_keys[i];
        const Key& spec = keys[i];
        if (spec.id == Calculator::Clear)
            key->setText(m_input.empty() ? "AC" : "C");
        if (spec.plate == Plate::Digit) {
            const bool enabled = acceptsKey(spec.id);
            if (key->isEnabled() != enabled) {
                key->setEnabled(enabled);
                key->setOpacity(enabled ? 1.0 : 0.36);
            }
        }
    }
    if (onFocusRequested)
        onFocusRequested();
}

void ProgrammerView::layout()
{
    constexpr double margin = 14;
    const double width = geometry().width;
    const double content = width - 2 * margin;
    m_expression->setGeometry({margin, 4, content - 36, 22});
    const double numberLeft = m_characterTable == CharacterTable::Off ? margin : margin + 152;
    m_display->setGeometry({numberLeft, 27, width - margin - 36 - numberLeft, 48});
    m_radix->setGeometry({width - margin - 30, 45, 30, 23});
    m_characterGlyph->setGeometry({margin, 32, 36, 38});
    const double codeX = margin + (m_characterGlyph->isVisible() ? 42 : 0);
    m_character->setGeometry({codeX, 42, margin + 148 - codeX, 25});
    m_characterChoices->setGeometry({margin, 87, 149, 30});
    m_widthPicker->setGeometry({margin + 181, 87, 91, 30});
    m_binaryToggle->setGeometry({margin + 296, 87, 106, 30});
    constexpr double baseWidth = 143;
    m_baseChoices->setGeometry({width - margin - baseWidth, 87, baseWidth, 30});
    m_bits->setGeometry({margin - 2, 125, content + 4, 84});
    const double top = 126 + (m_binaryVisible ? BinaryHeight : 0);
    const double keyGap = 7;
    const double keyWidth = (content - (keyColumns - 1) * keyGap) / keyColumns;
    const double keyHeight = (geometry().height - top - margin - 5 * keyGap) / 6;
    for (size_t i = 0; i < m_keys.size(); ++i)
        m_keys[i]->setGeometry({margin + (i % keyColumns) * (keyWidth + keyGap),
                                top + (i / keyColumns) * (keyHeight + keyGap), keyWidth, keyHeight});
}

void ProgrammerView::paint(Painter& painter)
{
    painter.fillRect({14, 79, geometry().width - 28, 1 / painter.scale()},
                     color(CalculatorColor::HistoryDivider));
}

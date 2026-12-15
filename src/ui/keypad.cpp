// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "keypad.h"

#include "colors.h"

#include "base/i18n.h"

#include "ui/icon.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

using namespace cutefish::ui;
using cutefish::i18n::tr;

static constexpr int kRows = 5;
// The gap between keys and the margin around them, as shares of a key's diameter.
static constexpr double kKeySpacing = 31.0 / 216;
static constexpr double kKeypadMargin = 58.0 / 216;
static constexpr double kTileAspect = 1.24;
static constexpr double kRimWidth = 4.0 / 216;

namespace {

struct KeyInfo
{
    const char* key;
    // A label, or the name of a glyph in icons/.
    const char* label;
    const char* glyph;
    KeypadButton::Kind kind;
    const char* secondary = nullptr;
    const char* secondaryLabel = nullptr;
    const char* secondaryHelp = "";
};

} // namespace

static const KeyInfo kKeys[] = {
    {Keypad::Backspace, nullptr, "backspace", KeypadButton::Kind::Utility},
    {Keypad::Clear, "AC", nullptr, KeypadButton::Kind::Utility},
    {"%", "%", nullptr, KeypadButton::Kind::Utility},
    {"÷", nullptr, "divide", KeypadButton::Kind::Accent},
    {"7", "7", nullptr, KeypadButton::Kind::Digit},
    {"8", "8", nullptr, KeypadButton::Kind::Digit},
    {"9", "9", nullptr, KeypadButton::Kind::Digit},
    {"×", nullptr, "multiply", KeypadButton::Kind::Accent},
    {"4", "4", nullptr, KeypadButton::Kind::Digit},
    {"5", "5", nullptr, KeypadButton::Kind::Digit},
    {"6", "6", nullptr, KeypadButton::Kind::Digit},
    {"−", nullptr, "minus", KeypadButton::Kind::Accent},
    {"1", "1", nullptr, KeypadButton::Kind::Digit},
    {"2", "2", nullptr, KeypadButton::Kind::Digit},
    {"3", "3", nullptr, KeypadButton::Kind::Digit},
    {"+", nullptr, "plus", KeypadButton::Kind::Accent},
    {Calculator::Sign.data(), nullptr, "change-sign", KeypadButton::Kind::Operator},
    {"0", "0", nullptr, KeypadButton::Kind::Digit},
    {".", ".", nullptr, KeypadButton::Kind::Digit},
    {"=", nullptr, "equals", KeypadButton::Kind::Accent},
};

static const KeyInfo kScientificKeys[] = {
    {"(", "(", nullptr, KeypadButton::Kind::Operator}, {")", ")", nullptr, KeypadButton::Kind::Operator},
    {"mc", "mc", nullptr, KeypadButton::Kind::Operator}, {"m+", "m+", nullptr, KeypadButton::Kind::Operator},
    {"m-", "m−", nullptr, KeypadButton::Kind::Operator}, {"mr", "mr", nullptr, KeypadButton::Kind::Operator},
    {"2nd", "2ⁿᵈ", nullptr, KeypadButton::Kind::Operator}, {"square", "x²", nullptr, KeypadButton::Kind::Operator},
    {"cube", "x³", nullptr, KeypadButton::Kind::Operator}, {"^", "xʸ", nullptr, KeypadButton::Kind::Operator},
    {"exp", "eˣ", nullptr, KeypadButton::Kind::Operator, "ypowx", "yˣ", "Enter the exponent, then yˣ, then the base"}, {"tenpow", "10ˣ", nullptr, KeypadButton::Kind::Operator, "twopow", "2ˣ"},
    {"reciprocal", "¹⁄ₓ", nullptr, KeypadButton::Kind::Operator}, {"sqrt", "²√x", nullptr, KeypadButton::Kind::Operator},
    {"cbrt", "∛x", nullptr, KeypadButton::Kind::Operator}, {"root", "ʸ√x", nullptr, KeypadButton::Kind::Operator},
    {"ln", "ln", nullptr, KeypadButton::Kind::Operator, "logbase", "log_y", "Enter the base, then the log key, then the number"}, {"log", "log₁₀", nullptr, KeypadButton::Kind::Operator, "log2", "log₂"},
    {"factorial", "x!", nullptr, KeypadButton::Kind::Operator}, {"sin", "sin", nullptr, KeypadButton::Kind::Operator, "asin", "sin⁻¹"},
    {"cos", "cos", nullptr, KeypadButton::Kind::Operator, "acos", "cos⁻¹"}, {"tan", "tan", nullptr, KeypadButton::Kind::Operator, "atan", "tan⁻¹"},
    {"e", "e", nullptr, KeypadButton::Kind::Operator}, {"EE", "EE", nullptr, KeypadButton::Kind::Operator},
    {"rand", "Rand", nullptr, KeypadButton::Kind::Operator}, {"sinh", "sinh", nullptr, KeypadButton::Kind::Operator, "asinh", "sinh⁻¹"},
    {"cosh", "cosh", nullptr, KeypadButton::Kind::Operator, "acosh", "cosh⁻¹"}, {"tanh", "tanh", nullptr, KeypadButton::Kind::Operator, "atanh", "tanh⁻¹"},
    {"pi", "π", nullptr, KeypadButton::Kind::Operator}, {"angle", "Rad", nullptr, KeypadButton::Kind::Operator},
};

// The accent shows only while the window is active, as the window controls'.
static bool isWindowActive(const View* view)
{
    const Window* window = view->window();
    return !window || window->isActive();
}

static double diameterForHeight(double height)
{
    return height / (kRows + (kRows - 1) * kKeySpacing + 2 * kKeypadMargin);
}

class KeypadButton::KeyLabel final : public Label
{
public:
    void setKeyText(const std::string& text)
    {
        if (text == this->text())
            return;
        Label::setText(text);
        m_position = Position::Plain;
        std::string base;
        std::string script;
        if (text == "log_y") {
            base = "log";
            script = "y";
            m_position = Position::Subscript;
        } else if (text == "flip₈" || text == "flip₁₆") {
            base = "flip";
            script = text == "flip₈" ? "8" : "16";
            m_position = Position::Subscript;
        } else if (text == "xʸ" || text == "yˣ") {
            base = text == "xʸ" ? "x" : "y";
            script = text == "xʸ" ? "y" : "x";
            m_position = Position::Superscript;
        } else if (text == "ʸ√x") {
            base = "√x";
            script = "y";
            m_position = Position::Index;
        }

        if (m_position != Position::Plain) {
            if (!m_script) {
                m_base = addChild<Label>();
                m_script = addChild<Label>();
                m_base->setVerticallyCentered(true);
                m_script->setVerticallyCentered(true);
            }
            m_base->setText(std::move(base));
            m_script->setText(std::move(script));
        }
        if (m_script) {
            m_base->setVisible(m_position != Position::Plain);
            m_script->setVisible(m_position != Position::Plain);
        }
        requestLayout();
    }

    void setKeyFontSize(double size)
    {
        m_size = size;
        Label::setFontSize(size);
        if (m_script && m_position != Position::Plain) {
            m_base->setFontSize(size);
            const bool numericSubscript = m_position == Position::Subscript && m_script->text() != "y";
            m_script->setFontSize(std::round(size * (numericSubscript ? 0.78 : 0.64)));
        }
    }

    SizeF sizeHint() const override
    {
        if (m_position == Position::Plain)
            return Label::sizeHint();
        const auto base = m_base->sizeHint();
        const auto script = m_script->sizeHint();
        return {base.width + script.width, base.height};
    }

protected:
    void layout() override
    {
        if (m_position == Position::Plain)
            return;
        const double height = geometry().height;
        const double base = m_base->sizeHint().width;
        const double script = m_script->sizeHint().width;
        const double x = (geometry().width - base - script) / 2;
        const bool index = m_position == Position::Index;
        const double shift = m_size * (m_position == Position::Subscript ? 0.24 : -0.29);
        m_base->setGeometry({x + (index ? script : 0), 0, base, height});
        m_script->setGeometry({x + (index ? 0 : base), shift, script, height});
    }

    void paint(Painter& painter) override
    {
        if (m_position == Position::Plain)
            Label::paint(painter);
    }

private:
    enum class Position { Plain, Subscript, Superscript, Index };
    Position m_position = Position::Plain;
    Label* m_base = nullptr;
    Label* m_script = nullptr;
    double m_size = 0;
};

KeypadButton::KeypadButton(const std::string& text, Kind kind, const std::string& glyph,
                           bool functionKey, double minimumGlyphSize)
    : m_kind(kind)
    , m_minimumGlyphSize(minimumGlyphSize)
    , m_scientificStyle(functionKey)
    , m_functionKey(functionKey)
{
    if (!glyph.empty()) {
        m_icon = addChild<Icon>(glyph);
        if (glyph == "backspace" || glyph == "convert-category")
            m_glyphScale = 0.38;
        if (glyph == "change-sign")
            m_glyphScale = 0.48;
        m_icon->setColor(kind == Kind::Accent ? ColorId::HighlightedText : ColorId::Text);
        return;
    }
    m_label = addChild<KeyLabel>();
    m_label->setKeyText(text);
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    m_label->setColor(kind == Kind::Accent ? ColorId::HighlightedText : ColorId::Text);
}

void KeypadButton::layout()
{
    const double height = geometry().height;
    if (m_label) {
        double ratio = m_functionKey ? 0.33 : 0.36;
        if (m_scientificStyle && m_kind == Kind::Digit)
            ratio = 0.40;
        double fontSize = std::round(height * ratio);
        m_label->setKeyFontSize(fontSize);
        const double maxTextWidth = geometry().width * (m_functionKey ? 0.76 : 0.84);
        const double naturalWidth = m_label->sizeHint().width;
        if (naturalWidth > maxTextWidth) {
            fontSize = std::max(9.0, std::floor(fontSize * maxTextWidth / naturalWidth));
            m_label->setKeyFontSize(fontSize);
        }
        m_label->setGeometry(localRect());
        const std::string& text = m_label->text();
        if (text.size() == 1 && text.front() >= '0' && text.front() <= '9') {
            // Center numeral ink rather than its line box as the keys grow.
            const RectF ink = m_label->inkBoundingRect();
            m_label->setBaseline((height - ink.height) / 2 - ink.y);
        }
    }
    if (m_icon) {
        const double size = std::max(m_minimumGlyphSize, height * m_glyphScale);
        m_icon->setSize(size);
        m_icon->setGeometry({(geometry().width - size) / 2, (height - size) / 2, size, size});
    }
}

void KeypadButton::paint(Painter& painter)
{
    CalculatorColor base;
    CalculatorColor rim;
    switch (m_kind) {
    case Kind::Digit:
        base = isPressed() ? CalculatorColor::KeyPressed : m_hovered ? CalculatorColor::KeyHovered : CalculatorColor::Key;
        rim = CalculatorColor::KeyRim;
        break;
    case Kind::Operator:
    case Kind::Utility:
        base = (isPressed() || m_selected) ? CalculatorColor::OperatorKeyPressed
               : m_hovered ? CalculatorColor::OperatorKeyHovered
                           : CalculatorColor::OperatorKey;
        rim = CalculatorColor::OperatorKeyRim;
        break;
    case Kind::Accent:
        if (!isWindowActive(this)) {
            base = CalculatorColor::InactiveAccentKey;
            rim = CalculatorColor::InactiveAccentKeyRim;
            break;
        }
        base = isPressed() ? CalculatorColor::AccentKeyPressed
               : m_hovered ? CalculatorColor::AccentKeyHovered
                           : CalculatorColor::AccentKey;
        rim = CalculatorColor::AccentKeyRim;
        break;
    }

    // Snap the plate to whole device pixels while keeping it inside its cell.
    const double scale = painter.scale();
    const Rect device = painter.snappedRect(localRect());
    const PointF offset = painter.offset();
    const RectF plate{device.x / scale - offset.x, device.y / scale - offset.y, device.width / scale,
                      device.height / scale};

    if (m_scientificStyle) {
        const bool dark = Theme::current().darkMode;
        Color fill = color(base);
        if (m_kind == Kind::Utility)
            fill = dark ? fill.lighter(1.60) : fill.darker(1.05);
        else if (m_kind == Kind::Accent && isWindowActive(this))
            fill = fill.darker(1.11);
        const Color border = dark ? fill.lighter(1.15) : fill.darker(1.07);
        // A half-height radius leaves curved ends and a short, flat center.
        painter.drawRoundedRect(plate, {plate.height / 2, 0, Corners::Circular}, fill, 1 / scale, border);
        return;
    }

    const Color fill = color(base);
    const Color edge = color(rim);
    const LinearGradient gradient{{plate.x, plate.y}, {plate.x, plate.bottom()},
                                  {{0, edge}, {0.3, fill}, {0.7, fill}, {1, edge}}};
    painter.fillRoundedRect(plate, plate.width / 2, gradient);
    const double inset = std::max(1.0, std::round(plate.width * kRimWidth * scale)) / scale;
    painter.fillEllipse(plate.adjusted(inset, inset, -inset, -inset), fill);
}

void KeypadButton::setScientificStyle(bool enabled)
{
    m_scientificStyle = enabled;
    requestPaint();
}

void KeypadButton::setKeyDown(bool down)
{
    if (down == m_keyDown)
        return;
    m_keyDown = down;
    requestPaint();
}

void KeypadButton::setSelected(bool selected)
{
    if (selected == m_selected) return;
    m_selected = selected;
    requestPaint();
}

void KeypadButton::setText(const std::string& text)
{
    if (m_label)
        m_label->setKeyText(text);
}

void KeypadButton::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void KeypadButton::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void KeypadButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestPaint();
}

void KeypadButton::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

Keypad::Keypad()
{
    createButtons(false);
}

void Keypad::createButtons(bool scientific)
{
    const auto keys = scientific ? std::span<const KeyInfo>(kScientificKeys) : std::span<const KeyInfo>(kKeys);
    auto& buttons = scientific ? m_scientificButtons : m_buttons;
    buttons.reserve(keys.size());
    for (const auto& info : keys) {
        const char* key = info.key;
        auto* button = addChild<KeypadButton>(info.label ? info.label : "", info.kind,
                                              info.glyph ? info.glyph : "", scientific);
        button->setName(std::string("key:") + key);
        if (std::string_view(key) == Calculator::Sign)
            button->setToolTip("Change sign");
        else if (std::string_view(key) == "2nd")
            button->setToolTip("Secondary functions");
        button->onClicked = [this, key] {
            if (onPressed)
                onPressed(key);
        };
        buttons.push_back(button);
    }
}

KeypadButton* Keypad::button(const std::string& key) const
{
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (key == kKeys[i].key)
            return m_buttons[i];
    }
    for (size_t i = 0; i < m_scientificButtons.size(); ++i) {
        if (key == kScientificKeys[i].key)
            return m_scientificButtons[i];
    }
    return nullptr;
}

void Keypad::setScientificMode(bool scientific)
{
    if (m_scientific == scientific) return;
    m_scientific = scientific;
    if (scientific && m_scientificButtons.empty())
        createButtons(true);
    for (KeypadButton* button : m_buttons)
        button->setScientificStyle(scientific);
    for (KeypadButton* button : m_scientificButtons) button->setVisible(scientific);
    requestLayout();
}

void Keypad::setConvertMode(bool enabled)
{
    if (enabled && !m_conversionCategory) {
        m_conversionCategory = addChild<KeypadButton>("", KeypadButton::Kind::Utility, "convert-category");
        m_conversionCategory->setName("convert-category");
    }
    if (m_conversionCategory)
        m_conversionCategory->setVisible(enabled);
    button("%")->setVisible(!enabled);
    requestLayout();
}

void Keypad::setSecondaryFunctions(bool secondary)
{
    for (size_t i = 0; i < m_scientificButtons.size(); ++i) {
        const auto& info = kScientificKeys[i];
        if (info.secondary) {
            m_scientificButtons[i]->setText(secondary ? info.secondaryLabel : info.label);
            m_scientificButtons[i]->setToolTip(secondary ? info.secondaryHelp : "");
        }
    }
    if (auto* toggle = button("2nd"))
        toggle->setSelected(secondary);
}

std::string_view Keypad::secondaryAction(std::string_view key)
{
    for (const auto& info : kScientificKeys) {
        if (info.secondary && key == info.key)
            return info.secondary;
    }
    return key;
}

std::string Keypad::keyGlyph(std::string_view key)
{
    for (const auto& info : kKeys) {
        if (key == info.key && info.glyph)
            return info.glyph;
    }
    return {};
}

void Keypad::setDegrees(bool degrees)
{
    if (auto* key = button("angle")) {
        key->setText(degrees ? tr("Rad") : tr("Deg"));
        key->setToolTip(degrees ? tr("Switch to radians") : tr("Switch to degrees"));
    }
}

double Keypad::fittingHeight(double width)
{
    return fittingHeight(width, 4);
}

double Keypad::fittingHeight(double width, int columns)
{
    const double diameter = width / (columns * (columns == 4 ? 1 : kTileAspect) + (columns - 1) * kKeySpacing + 2 * kKeypadMargin);
    return diameter * (kRows + (kRows - 1) * kKeySpacing + 2 * kKeypadMargin);
}

void Keypad::layout()
{
    // Positions are fractional; the plates snap to the device grid as they paint.
    const double width = geometry().width;
    const double height = geometry().height;
    const double aspect = m_scientific ? kTileAspect : 1;
    const double widthDiameter = width / (columns() * aspect + (columns() - 1) * kKeySpacing + 2 * kKeypadMargin);
    const double diameter = std::max(0.0, std::min(widthDiameter, diameterForHeight(height)));
    const double keyWidth = diameter * aspect;
    const double horizontalPitch = keyWidth + diameter * kKeySpacing;
    const double verticalPitch = diameter * (1 + kKeySpacing);
    const double gridWidth = columns() * keyWidth + (columns() - 1) * diameter * kKeySpacing;
    const double gridHeight = kRows * diameter + (kRows - 1) * diameter * kKeySpacing;
    const double x = (width - gridWidth) / 2;
    const double y = (height - gridHeight) / 2;
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const int column = (m_scientific ? 6 : 0) + int(i) % 4;
        const int row = int(i) / 4;
        m_buttons[i]->setGeometry({x + column * horizontalPitch, y + row * verticalPitch, keyWidth, diameter});
    }
    if (m_conversionCategory && m_conversionCategory->isVisible())
        m_conversionCategory->setGeometry(button("%")->geometry());
    for (size_t i = 0; i < m_scientificButtons.size(); ++i) {
        const int column = int(i) % 6;
        const int row = int(i) / 6;
        m_scientificButtons[i]->setGeometry({x + column * horizontalPitch, y + row * verticalPitch, keyWidth, diameter});
    }
}

void Keypad::paint(Painter& painter)
{
    if (m_scientific)
        return;
    for (const KeypadButton* button : m_buttons) {
        const RectF rect = button->geometry();
        painter.drawShadow(rect, rect.width / 2, rect.width * 0.1, color(CalculatorColor::KeyShadow),
                           {0, rect.width * 0.04});
    }
}

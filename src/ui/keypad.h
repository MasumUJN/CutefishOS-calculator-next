// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "calculator.h"

#include "ui/view.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace cutefish::ui {
class Icon;
class Label;
}

// A key with a label or a glyph, painted as a circle in Basic or a capsule in Scientific.
class KeypadButton : public cutefish::ui::View
{
public:
    enum class Kind {
        Digit,
        // Scientific functions and change sign.
        Operator,
        // Backspace, clear, and percent.
        Utility,
        // Arithmetic and equals.
        Accent,
    };

    KeypadButton(const std::string& text, Kind kind, const std::string& glyph = {}, bool functionKey = false,
                 double minimumGlyphSize = 0);

    bool isPressed() const { return m_pressed || m_keyDown; }
    // Shown pressed while a keyboard key holds it.
    void setKeyDown(bool down);
    void setSelected(bool selected);
    void setScientificStyle(bool enabled);
    void setText(const std::string& text);

    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    Kind m_kind;
    class KeyLabel;
    KeyLabel* m_label = nullptr;
    cutefish::ui::Icon* m_icon = nullptr;
    // The glyph's size as a share of the key's.
    double m_glyphScale = 0.29;
    double m_minimumGlyphSize;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_keyDown = false;
    bool m_selected = false;
    bool m_scientificStyle = false;
    bool m_functionKey = false;
};

// Basic and Scientific grids, centered within the available area.
class Keypad : public cutefish::ui::View
{
public:
    // What the keys send: the digits and operators as they read, Clear for
    // C/AC and Backspace for the backspace key, as the calculator takes them.
    static constexpr const char* Clear = Calculator::Clear.data();
    static constexpr const char* Backspace = Calculator::Backspace.data();

    Keypad();

    // The height that fits keys as large as the width allows.
    static double fittingHeight(double width);
    static double fittingHeight(double width, int columns);
    int columns() const { return m_scientific ? 10 : 4; }
    bool scientificMode() const { return m_scientific; }
    void setScientificMode(bool scientific);
    void setConvertMode(bool enabled);
    KeypadButton* conversionCategory() const { return m_conversionCategory; }
    void setSecondaryFunctions(bool secondary);
    static std::string_view secondaryAction(std::string_view key);
    static std::string keyGlyph(std::string_view key);
    void setDegrees(bool degrees);

    const std::vector<KeypadButton*>& buttons() const { return m_buttons; }
    const std::vector<KeypadButton*>& scientificButtons() const { return m_scientificButtons; }
    KeypadButton* button(const std::string& key) const;

    std::function<void(const std::string& key)> onPressed;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    void createButtons(bool scientific);
    std::vector<KeypadButton*> m_buttons;
    std::vector<KeypadButton*> m_scientificButtons;
    KeypadButton* m_conversionCategory = nullptr;
    bool m_scientific = false;
};

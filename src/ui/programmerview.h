// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include "programmer_engine.h"
#include "ui/view.h"

#include <array>
#include <functional>
#include <vector>

namespace cutefish::ui { class Button; class ComboBox; class Label; }
class KeypadButton;

class ProgrammerView final : public cutefish::ui::View
{
public:
    ProgrammerView();

    static constexpr double Width = 610;
    static constexpr double Height = 545;
    static constexpr double BinaryHeight = 92;
    bool showsBinary() const { return m_binaryVisible; }
    bool acceptsKey(std::string_view key) const;
    void press(std::string_view key);
    void paste(std::string_view value);
    const std::string& valueText() const { return m_valueText; }
    std::function<void()> onFocusRequested;
    std::function<void()> onSizeChanged;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter&) override;

private:
    using Token = ProgrammerEngine::Token;
    bool needsOperand() const;
    uint64_t previewValue() const;
    std::string format(uint64_t value) const;
    void refresh();
    void putValue(uint64_t value, bool extend);
    void equals();
    void setWidth(ProgrammerEngine::Width width);
    void toggleBinary();

    class BitGrid;
    class ChoiceStrip;
    enum class CharacterTable { Off, Ascii, Unicode };
    ProgrammerEngine m_value;
    ProgrammerEngine::Base m_base = ProgrammerEngine::Base::Hexadecimal;
    CharacterTable m_characterTable = CharacterTable::Off;
    std::vector<Token> m_input;
    std::vector<Token> m_completed;
    std::optional<Token> m_repeat;
    std::string m_valueText;
    const char* m_error = nullptr;
    bool m_extending = false;
    bool m_afterEquals = false;
    bool m_binaryVisible = true;
    cutefish::ui::Label* m_expression;
    cutefish::ui::Label* m_display;
    cutefish::ui::Label* m_radix;
    cutefish::ui::Label* m_character;
    cutefish::ui::Label* m_characterGlyph;
    ChoiceStrip* m_baseChoices;
    ChoiceStrip* m_characterChoices;
    cutefish::ui::ComboBox* m_widthPicker;
    cutefish::ui::Button* m_binaryToggle;
    BitGrid* m_bits;
    std::vector<KeypadButton*> m_keys;
};

// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "calculator.h"
#include "scientific_evaluator.h"

#include "base/signal.h"
#include "ui/window.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>

class ExpressionField;
class HistoryView;
class Keypad;

namespace cutefish::ui {
class AboutDialog;
class Menu;
struct KeyEvent;
}

// The calculator's window: the history alongside the expression and keypad.
class CalculatorWindow
{
public:
    static constexpr double HeaderHeight = 40;
    // The Basic footprint measured from the stock calculator.
    static constexpr double BasicWidth = 280;
    static constexpr double BasicHeight = 501;
    static constexpr double ScientificWidth = 720;
    static constexpr double HistoryWidth = 174;
    static constexpr double ExpressionHeight = 64;

    // Preferred window sizes for Basic, Scientific and the optional sidebar.
    static cutefish::ui::SizeF size();
    static cutefish::ui::SizeF size(bool scientific);
    static cutefish::ui::SizeF size(bool scientific, bool historyVisible);

    CalculatorWindow();
    ~CalculatorWindow();

    cutefish::ui::Window& window() { return m_window; }
    Calculator& calculator() { return m_calculator; }

    // What a keypad key does to the expression; Keypad::Backspace for the glyph key.
    void press(const std::string& key);
    // The expression as shown, to the clipboard.
    void copy();
    // Text as if typed: the characters the keypad has, by the same rules; the
    // rest, commas among them, as thousands separators usually are, skipped.
    void paste(const std::string& text);
    void pasteClipboard();
    void clearHistory();
    void setScientificMode(bool scientific);
    void setConvertMode();
    void setProgrammerMode();
    void setHistoryVisible(bool visible);
    bool historyVisible() const;
    cutefish::ui::Window* openModeMenu();
    void closeModeMenu();
    bool scientificMode() const { return m_mode == Mode::Scientific; }
    void setDegrees(bool degrees);
    void setDecimalPlaces(std::optional<int> places);
    bool degrees() const { return m_degrees; }

    const std::string& expression() const;
    ExpressionField* expressionField() const;
    HistoryView* history() const;
    Keypad* keypad() const;

private:
    class Root;
    enum class Mode { Basic, Scientific, Convert, Programmer };
    void setMode(Mode mode);
    bool convertMode() const { return m_mode == Mode::Convert; }
    bool programmerMode() const { return m_mode == Mode::Programmer; }
    bool supportsHistory() const { return m_mode == Mode::Basic || m_mode == Mode::Scientific; }

    // A keyboard key holds its keypad key down until it is let go.
    bool keyPress(const cutefish::ui::KeyEvent& event);
    bool keyRelease(const cutefish::ui::KeyEvent& event);
    void releaseKeys();
    // After the expression or the history changed.
    void update(const char* error = nullptr);
    void resizeForMode();
    void buildMainMenu();
    void openAbout();
    void retranslate();

    Calculator m_calculator;
    ScientificEvaluator m_scientificEvaluator;
    std::string m_scientificExpression;
    std::string m_scientificOperation;
    std::optional<long double> m_scientificResult;
    std::optional<int> m_decimalPlaces;
    Mode m_mode = Mode::Basic;
    bool m_restoreHistory = false;
    // Where a new entry replaces an evaluated result or a recalled operand.
    std::optional<size_t> m_scientificReplaceOnNumber;
    bool m_scientificSecondFunctions = false;
    bool m_degrees = true;
    cutefish::ui::Window m_window;
    Root* m_root;
    std::unique_ptr<cutefish::ui::Menu> m_mainMenu;
    std::unique_ptr<cutefish::ui::Menu> m_modeMenu;
    std::unique_ptr<cutefish::ui::AboutDialog> m_about;
    // The keypad keys held down from the keyboard, by the keyboard key.
    std::map<uint64_t, std::string> m_heldKeys;
    cutefish::base::Subscription m_languageChanged;
    // Releasing this token invalidates outstanding clipboard replies.
    std::shared_ptr<const int> m_pasteSession;
};

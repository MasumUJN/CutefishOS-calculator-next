// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "scenario.h"
#include "historyview.h"

#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/icon.h"
#include "ui/menu.h"
#include "ui/window.h"

#include <gtest/gtest.h>

using namespace cutefish::ui;

static std::string clipboardText()
{
    std::string text;
    Clipboard::requestText([&](std::string copied) { text = std::move(copied); });
    return text;
}

static void pasteText(TestDriver& driver, const std::string& text)
{
    Clipboard::setText(text);
    driver.chooseMenuItem("Edit", "Paste");
}

static KeyEvent shortcut(char letter, uint32_t keycode)
{
    KeyEvent event;
    event.key = key::letter(letter);
    event.keycode = keycode;
    event.modifiers = ControlModifier;
    return event;
}

TEST(MenuTest, MainMenu)
{
    Scenario scenario;
    const Menu* menu = scenario.driver.window().mainMenu();
    ASSERT_NE(menu, nullptr);
    EXPECT_EQ(menu->submenu(0)->role(), MenuRole::Application);
    ASSERT_NE(menu->submenu(1), nullptr);
    EXPECT_EQ(menu->submenu(3)->role(), MenuRole::Windows);
}

TEST(MenuTest, CopyPasteAndClearHistory)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    for (const char* key : {"key:1", "key:2", "key:×", "key:3"})
        driver.click(key);
    driver.chooseMenuItem("Edit", "Copy");
    EXPECT_EQ(clipboardText(), "12×3");

    // Pasted text goes in as typed, skipping what the keypad does not have.
    driver.click("key:CLEAR");
    pasteText(driver, "1,234.5 + 10% =");
    EXPECT_EQ(driver.text("expression"), "1,234.5+10%");
    pasteText(driver, "*2-1/4");
    EXPECT_EQ(driver.text("expression"), "1,234.5+10%×2−1÷4");
    driver.click("key:CLEAR");
    pasteText(driver, "..5x+−3");
    EXPECT_EQ(driver.text("expression"), "0.5−3");

    // The same from the keyboard.
    driver.setKeyboardFocus(true);
    driver.pressKey(shortcut('c', 46));
    driver.releaseKey(shortcut('c', 46));
    EXPECT_EQ(clipboardText(), "0.5−3");
    driver.click("key:CLEAR");
    driver.pressKey(shortcut('v', 47));
    driver.releaseKey(shortcut('v', 47));
    EXPECT_EQ(driver.text("expression"), "0.5−3");

    driver.click("key:=");
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_EQ(driver.findAll("history:entry").size(), 1u);
    driver.chooseMenuItem("Edit", "Clear History");
    EXPECT_EQ(driver.findAll("history:entry").size(), 0u);
    EXPECT_EQ(driver.text("expression"), "-2.5");
}

TEST(MenuTest, HeaderModeSelectorAndHistoryToggle)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    const SizeF closed = driver.window().size();
    EXPECT_FALSE(scenario.app().historyVisible());
    for (const char* key : {"key:1", "key:+", "key:2", "key:="}) driver.click(key);
    ASSERT_EQ(scenario.app().calculator().history().size(), 1u);
    EXPECT_EQ(scenario.app().history()->count(), 0u);
    EXPECT_FALSE(scenario.app().history()->isVisible());
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_TRUE(scenario.app().historyVisible());
    EXPECT_TRUE(scenario.app().history()->isVisible());
    EXPECT_EQ(driver.window().size(), CalculatorWindow::size(false, true));
    EXPECT_EQ(driver.window().size().height, closed.height);
    EXPECT_EQ(driver.text("history:result"), "3");
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_EQ(driver.window().size(), closed);
    EXPECT_FALSE(scenario.app().history()->isVisible());
    driver.click("calculator-mode-selector");
    EXPECT_TRUE(driver.choosePopupItem("Scientific"));
    EXPECT_TRUE(scenario.app().scientificMode());
    ASSERT_TRUE(driver.click("key:5"));
    ASSERT_TRUE(driver.click("calculator-mode-selector"));
    EXPECT_TRUE(driver.choosePopupItem("Programmer"));
    EXPECT_TRUE(driver.shows("programmer-value"));
    EXPECT_FALSE(scenario.app().scientificMode());
    ASSERT_TRUE(driver.click("calculator-mode-selector"));
    ASSERT_TRUE(driver.choosePopupItem("Scientific"));
    EXPECT_TRUE(scenario.app().scientificMode());
    EXPECT_EQ(driver.text("expression"), "5");
    driver.click("calculator-history-toggle");
    EXPECT_TRUE(scenario.app().historyVisible());
    EXPECT_TRUE(scenario.app().history()->isVisible());
    EXPECT_EQ(scenario.app().history()->count(), 1u);
}

TEST(MenuTest, HistoryRecallCopyDeleteAndToggle)
{
    Scenario scenario(1.75);
    TestDriver& driver = scenario.driver;
    for (const char* key : {"key:1", "key:+", "key:2", "key:=", "key:4", "key:×", "key:5", "key:="})
        ASSERT_TRUE(driver.click(key));
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_TRUE(driver.showsText("Today"));
    EXPECT_EQ(driver.countShown("history:copy"), 0u);
    ASSERT_TRUE(driver.click("history:row:1"));
    EXPECT_EQ(driver.text("expression"), "1+2");
    EXPECT_EQ(driver.countShown("history:copy"), 1u);
    const auto* action = driver.findAll("history:delete").at(1);
    ASSERT_TRUE(action->isVisible());
    EXPECT_EQ(action->toolTip(), "Delete calculation");
    const auto* icon = dynamic_cast<const Icon*>(action->children().back().get());
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(icon->iconName(), "history-trash");
    ASSERT_TRUE(driver.click("history:copy"));
    EXPECT_EQ(clipboardText(), "3");

    ASSERT_TRUE(driver.click("history:row:1", MouseButton::Right));
    ASSERT_TRUE(driver.choosePopupItem("Copy Expression"));
    EXPECT_EQ(clipboardText(), "1+2");
    ASSERT_TRUE(driver.click("history:delete"));
    EXPECT_EQ(driver.text("history:entry"), "4×5");
    EXPECT_FALSE(driver.shows("history:delete"));

    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_EQ(driver.window().size(), CalculatorWindow::size(false, false));
    EXPECT_FALSE(driver.shows("history:entry"));
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    EXPECT_EQ(driver.text("history:result"), "20");
    ASSERT_TRUE(driver.click("history:row:0"));
    ASSERT_TRUE(driver.click("history:delete"));
    EXPECT_EQ(scenario.app().history()->count(), 0u);
}


TEST(MenuTest, ModeMenuOnlyShowsCalculatorModes)
{
    Scenario scenario;
    Window* popup = scenario.app().openModeMenu();
    ASSERT_NE(popup, nullptr);
    TestDriver menu(*popup, [](const std::string& message) { ADD_FAILURE() << message; });
    for (const char* name : {"Basic", "Scientific", "Programmer", "Convert"})
        EXPECT_TRUE(menu.showsText(name)) << name;
    EXPECT_FALSE(menu.showsText("RPN Mode"));
    EXPECT_FALSE(menu.showsText("Math Notes…"));
    scenario.app().closeModeMenu();
}

TEST(MenuTest, ClickingCalculatorDismissesHistorySelection)
{
    Scenario scenario(1.75);
    TestDriver& driver = scenario.driver;
    for (const char* key : {"key:1", "key:+", "key:2", "key:="})
        ASSERT_TRUE(driver.click(key));
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    ASSERT_TRUE(driver.click("history:row:0"));
    ASSERT_TRUE(driver.shows("history:delete"));
    ASSERT_TRUE(driver.click("expressionRow"));
    EXPECT_FALSE(driver.shows("history:delete"));
    EXPECT_EQ(driver.text("expression"), "1+2");

    ASSERT_TRUE(driver.click("history:row:0"));
    ASSERT_TRUE(driver.shows("history:copy"));
    ASSERT_TRUE(driver.click("key:4"));
    EXPECT_FALSE(driver.shows("history:copy"));
    EXPECT_EQ(driver.text("expression"), "1+24");
    EXPECT_EQ(driver.text("history:result"), "3");
    EXPECT_TRUE(scenario.app().historyVisible());
}


TEST(MenuTest, OversizedClipboardInputLeavesTheExpressionUnchanged)
{
    for (const bool scientific : {false, true}) {
        Scenario scenario;
        scenario.app().setScientificMode(scientific);
        auto& driver = scenario.driver;
        ASSERT_TRUE(driver.click("key:7"));
        pasteText(driver, std::string(ScientificEvaluator::MaximumExpressionBytes + 1, '2'));
        EXPECT_TRUE(driver.shows("expression-error"));
        EXPECT_EQ(driver.text("expression"), "7");
        pasteText(driver, "2");
        EXPECT_FALSE(driver.shows("expression-error"));
        EXPECT_EQ(driver.text("expression"), "72");
    }
}

TEST(MenuTest, ConvertUsesBasicKeypadAndKeepsCalculatorState)
{
    Scenario scenario(1.75);
    TestDriver& driver = scenario.driver;
    const RectF percent = driver.frame("key:%");
    ASSERT_TRUE(driver.click("key:7"));
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    ASSERT_TRUE(driver.click("calculator-mode-selector"));
    ASSERT_TRUE(driver.choosePopupItem("Convert"));
    EXPECT_EQ(driver.window().size(), CalculatorWindow::size());
    EXPECT_FALSE(driver.shows("calculator-history-toggle"));
    EXPECT_FALSE(driver.shows("key:sin"));
    EXPECT_FALSE(driver.shows("key:%"));
    EXPECT_TRUE(driver.shows("convert-category"));
    const RectF category = driver.frame("convert-category");
    EXPECT_EQ(category.x, percent.x);
    EXPECT_EQ(category.y, percent.y);
    const RectF from = driver.frame("convert-from");
    const RectF to = driver.frame("convert-to");
    const RectF swap = driver.frame("convert-swap");
    EXPECT_LT(swap.right(), from.x);
    EXPECT_DOUBLE_EQ(swap.y + swap.height / 2, (from.y + from.height / 2 + to.y + to.height / 2) / 2);

    for (const char* key : {"key:1", "key:4", "key:3"})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("convert-input"), "143");
    EXPECT_EQ(driver.text("convert-result"), "514.8");
    driver.chooseMenuItem("Edit", "Copy");
    EXPECT_EQ(clipboardText(), "514.8");

    ASSERT_TRUE(driver.click("convert-swap"));
    EXPECT_EQ(driver.text("convert-result"), "143");
    driver.setKeyboardFocus(true);
    driver.typeKey('8', NoModifier, "8");
    EXPECT_EQ(driver.text("convert-input"), "8");
    ASSERT_TRUE(driver.click("convert-to"));
    ASSERT_TRUE(driver.choosePopupItem("mph"));
    EXPECT_EQ(driver.text("convert-result"), "4.971");
    ASSERT_TRUE(driver.click("key:CLEAR"));
    driver.setKeyboardFocus(true);
    driver.typeKey('2', NoModifier, "2");
    EXPECT_EQ(driver.text("convert-result"), "1.2427");
    ASSERT_TRUE(driver.click("convert-swap"));
    EXPECT_EQ(driver.text("convert-result"), "2");

    ASSERT_TRUE(driver.click("calculator-mode-selector"));
    ASSERT_TRUE(driver.choosePopupItem("Basic"));
    EXPECT_TRUE(scenario.app().historyVisible());
    EXPECT_EQ(driver.text("expression"), "7");
    EXPECT_FALSE(driver.shows("convert-input"));
    EXPECT_FALSE(driver.shows("convert-category"));
    EXPECT_TRUE(driver.shows("key:%"));
}

TEST(MenuTest, ConvertChangesCategoryAndEvaluatesInput)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    driver.chooseMenuItem("View", "Convert");
    ASSERT_TRUE(driver.click("convert-category"));
    ASSERT_TRUE(driver.choosePopupItem("Temperature"));
    for (const char* key : {"key:0", "key:0"})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("convert-input"), "0");
    EXPECT_EQ(driver.text("convert-result"), "32");
    ASSERT_TRUE(driver.click("convert-from"));
    ASSERT_TRUE(driver.choosePopupItem("°F"));
    ASSERT_TRUE(driver.click("convert-to"));
    ASSERT_TRUE(driver.choosePopupItem("°C"));
    ASSERT_TRUE(driver.click("key:CLEAR"));
    pasteText(driver, "27 + 5");
    EXPECT_EQ(driver.text("convert-result"), "0");
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("convert-input"), "32");
    ASSERT_TRUE(driver.click("key:SIGN"));
    EXPECT_EQ(driver.text("convert-input"), "-32");
    ASSERT_TRUE(driver.click("key:1"));
    ASSERT_TRUE(driver.click("key:÷"));
    EXPECT_EQ(driver.text("convert-result"), "—");
    ASSERT_TRUE(driver.click("key:0"));
    EXPECT_EQ(driver.text("convert-result"), "—");
}

// SPDX-License-Identifier: BSD-3-Clause

#include "scenario.h"
#include "colors.h"

#include "ui/clipboard.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/keys.h"
#include "ui/test_input.h"

using namespace cutefish::ui;

namespace {
void select(TestDriver& driver, const char* picker, const char* option)
{
    ASSERT_TRUE(driver.click(picker));
    ASSERT_TRUE(driver.choosePopupItem(option));
}

void press(TestDriver& driver, std::initializer_list<const char*> keys)
{
    for (const char* key : keys)
        ASSERT_TRUE(driver.click(std::string("programmer-key:") + key)) << key;
}
}

TEST(ProgrammerModeTest, BasesWidthsAndEditableBitsStayInSync)
{
    Scenario scenario(1.75);
    auto& driver = scenario.driver;
    ASSERT_TRUE(driver.click("calculator-mode-selector"));
    ASSERT_TRUE(driver.choosePopupItem("Programmer"));
    press(driver, {"FF"});
    EXPECT_EQ(driver.text("programmer-value"), "FF");
    ASSERT_TRUE(driver.click("programmer-base:10"));
    EXPECT_EQ(driver.text("programmer-value"), "255");
    EXPECT_FALSE(driver.find("programmer-key:F")->isEnabled());
    ASSERT_TRUE(driver.click("programmer-base:8"));
    EXPECT_EQ(driver.text("programmer-value"), "377");
    EXPECT_FALSE(driver.find("programmer-key:8")->isEnabled());
    EXPECT_FALSE(driver.find("programmer-key:9")->isEnabled());
    select(driver, "programmer-width", "8-bit");
    EXPECT_FALSE(driver.find("bit:8")->isEnabled());
    ASSERT_TRUE(driver.click("bit:0"));
    EXPECT_EQ(driver.text("bit:0"), "0");
    EXPECT_EQ(driver.text("programmer-value"), "376");
    const SizeF full = driver.window().size();
    ASSERT_TRUE(driver.click("programmer-binary-toggle"));
    EXPECT_FALSE(driver.shows("bit:0"));
    EXPECT_LT(driver.window().size().height, full.height);
    ASSERT_TRUE(driver.click("programmer-binary-toggle"));
    EXPECT_EQ(driver.window().size(), full);
    EXPECT_EQ(driver.text("programmer-value"), "376");
    select(driver, "programmer-width", "16-bit");
    EXPECT_TRUE(driver.find("bit:8")->isEnabled());
    EXPECT_FALSE(driver.find("bit:16")->isEnabled());
    scenario.app().paste("0b100000001");
    EXPECT_EQ(driver.text("programmer-value"), "401");
    select(driver, "programmer-width", "64-bit");
    ASSERT_TRUE(driver.click("bit:63"));
    EXPECT_EQ(driver.text("programmer-value"), "1000000000000000000401");
}

TEST(ProgrammerModeTest, IntegerArithmeticPrecedenceAndRepeatedEquals)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    driver.chooseMenuItem("View", "Programmer");
    ASSERT_TRUE(driver.click("programmer-base:10"));
    press(driver, {"2", "+", "3", "×", "4", "="});
    EXPECT_EQ(driver.text("programmer-value"), "14");
    EXPECT_EQ(driver.text("programmer-expression"), "2 + 3 × 4");
    press(driver, {"="});
    EXPECT_EQ(driver.text("programmer-value"), "26");
    press(driver, {"CLEAR", "(", "2", "+", "3", ")", "×", "4", "="});
    EXPECT_EQ(driver.text("programmer-value"), "20");
    press(driver, {"CLEAR", "9", "9", "÷", "1", "0", "="});
    EXPECT_EQ(driver.text("programmer-value"), "9");
    press(driver, {"CLEAR", "9", "mod", "4", "="});
    EXPECT_EQ(driver.text("programmer-value"), "1");
    press(driver, {"÷", "0", "="});
    EXPECT_EQ(driver.text("programmer-expression"), "Cannot divide by zero");
    press(driver, {"BACKSPACE", "2", "="});
    EXPECT_EQ(driver.text("programmer-value"), "0");
}

TEST(ProgrammerModeTest, HexKeyboardAndCharacterLookup)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setProgrammerMode();
    ASSERT_TRUE(driver.click("programmer-table:Unicode"));
    driver.setKeyboardFocus(true);
    for (const char c : std::string_view("1f308"))
        driver.typeKey(c, NoModifier, std::string(1, c));
    EXPECT_EQ(driver.text("programmer-value"), "1F308");
    EXPECT_EQ(driver.text("programmer-character"), "U+1F308");
    EXPECT_EQ(driver.text("programmer-character-glyph"), "🌈");
    EXPECT_LT(driver.frame("programmer-character-glyph").right(), driver.frame("programmer-value").x);
    ASSERT_TRUE(driver.click("programmer-table:Unicode"));
    EXPECT_FALSE(driver.shows("programmer-character-glyph"));
    ASSERT_TRUE(driver.click("programmer-table:Unicode"));
    scenario.app().paste("0xD800");
    EXPECT_EQ(driver.text("programmer-character"), "Out of range");
    ASSERT_TRUE(driver.click("programmer-table:ASCII"));
    scenario.app().paste("0x41");
    EXPECT_EQ(driver.text("programmer-character"), "U+0041");
    EXPECT_EQ(driver.text("programmer-character-glyph"), "A");
    scenario.app().paste("0x0A");
    EXPECT_EQ(driver.text("programmer-character"), "U+000A  LF");
    driver.chooseMenuItem("Edit", "Copy");
    std::string copied;
    Clipboard::requestText([&](std::string value) { copied = std::move(value); });
    EXPECT_EQ(copied, "A");
}

TEST(ProgrammerModeTest, BitwiseKeysApplyAtSelectedWordWidth)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setProgrammerMode();
    select(driver, "programmer-width", "8-bit");
    struct Sample { const char* value; const char* key; const char* right; const char* expected; };
    constexpr Sample samples[] = {
        {"A5", "AND", "3", "1"}, {"A5", "OR", "3", "A7"}, {"A5", "XOR", "3", "A6"},
        {"A5", "NOR", "3", "58"},
        {"A5", "NOT", "", "5A"}, {"A5", "SIGN", "", "5B"}, {"81", "ROL", "", "3"},
        {"81", "ROR", "", "C0"}, {"81", "<<", "", "2"}, {"81", ">>", "", "40"},
        {"81", "X<<Y", "2", "4"}, {"81", "X>>Y", "2", "20"},
    };
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.key);
        press(driver, {"CLEAR"});
        scenario.app().paste(sample.value);
        press(driver, {sample.key});
        if (*sample.right)
            press(driver, {sample.right});
        press(driver, {"="});
        EXPECT_EQ(driver.text("programmer-value"), sample.expected);
    }
    select(driver, "programmer-width", "32-bit");
    press(driver, {"CLEAR"});
    scenario.app().paste("12345678");
    press(driver, {"FLIP8", "="});
    EXPECT_EQ(driver.text("programmer-value"), "78563412");
    press(driver, {"CLEAR"});
    scenario.app().paste("12345678");
    press(driver, {"FLIP16", "="});
    EXPECT_EQ(driver.text("programmer-value"), "56781234");
}

TEST(ProgrammerModeTest, KeepsOtherModesAndItsOwnInputSeparate)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    ASSERT_TRUE(driver.click("key:7"));
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    scenario.app().setProgrammerMode();
    press(driver, {"A", "00"});
    scenario.app().setConvertMode();
    ASSERT_TRUE(driver.shows("convert-input"));
    scenario.app().setScientificMode(false);
    EXPECT_TRUE(scenario.app().historyVisible());
    EXPECT_EQ(driver.text("expression"), "7");
    scenario.app().setProgrammerMode();
    EXPECT_EQ(driver.text("programmer-value"), "A00");
    EXPECT_FALSE(driver.shows("calculator-history-toggle"));
}


TEST(ProgrammerModeTest, KeyOrderAndFourBitGroups)
{
    Scenario scenario(1.75);
    auto& driver = scenario.driver;
    scenario.app().setProgrammerMode();
    constexpr const char* order[][7] = {
        {"BACKSPACE", "(", ")", "D", "E", "F", "CLEAR"},
        {"AND", "OR", "XOR", "A", "B", "C", "÷"},
        {"NOR", "<<", ">>", "7", "8", "9", "×"},
        {"NOT", "X<<Y", "X>>Y", "4", "5", "6", "−"},
        {"SIGN", "ROL", "ROR", "1", "2", "3", "+"},
        {"mod", "FLIP8", "FLIP16", "FF", "0", "00", "="},
    };
    double previousY = -1;
    for (const auto& row : order) {
        double previousX = -1;
        const double rowY = driver.frame(std::string("programmer-key:") + row[0]).y;
        EXPECT_GT(rowY, previousY);
        for (const char* key : row) {
            const auto rect = driver.frame(std::string("programmer-key:") + key);
            EXPECT_GT(rect.x, previousX) << key;
            EXPECT_DOUBLE_EQ(rect.y, rowY) << key;
            previousX = rect.x;
        }
        previousY = rowY;
    }
    for (const char* key : {"NAND", "XNOR", "ASR", "REV"})
        EXPECT_FALSE(driver.shows(std::string("programmer-key:") + key));
    EXPECT_EQ(driver.text("programmer-key:FLIP8"), "flip₈");
    EXPECT_EQ(driver.text("programmer-key:FLIP16"), "flip₁₆");
    EXPECT_EQ(driver.text("bit-group:0"), "63–60");
    EXPECT_EQ(driver.text("bit-group:15"), "3–0");
    const double inner = driver.frame("bit:62").x - driver.frame("bit:63").x;
    const double between = driver.frame("bit:59").x - driver.frame("bit:60").x;
    EXPECT_GT(between, inner);
}


TEST(ProgrammerModeTest, SelectorsShareAnOperatorTrackAndSlideTheAccent)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setProgrammerMode();
    const RectF ascii = driver.frame("programmer-table:ASCII");
    const RectF unicode = driver.frame("programmer-table:Unicode");
    const RectF octal = driver.frame("programmer-base:8");
    const RectF decimal = driver.frame("programmer-base:10");
    const RectF hex = driver.frame("programmer-base:16");
    const RectF width = driver.frame("programmer-width");
    const RectF binary = driver.frame("programmer-binary-toggle");
    EXPECT_DOUBLE_EQ(ascii.right(), unicode.x);
    EXPECT_DOUBLE_EQ(octal.right(), decimal.x);
    EXPECT_DOUBLE_EQ(decimal.right(), hex.x);

    const auto pixel = [](const Image& frame, RectF cell) {
        return frame.pixel(static_cast<int>(cell.x + cell.width / 2), static_cast<int>(cell.y + 6));
    };
    auto& window = driver.window();
    const Image before = window.grab();
    EXPECT_EQ(pixel(before, hex), color(ColorId::Highlight));
    EXPECT_EQ(pixel(before, decimal), color(CalculatorColor::OperatorKey));
    EXPECT_EQ(pixel(before, width), pixel(before, decimal));
    EXPECT_EQ(pixel(before, binary), pixel(before, decimal));
    TestInput::click(window, {decimal.x + decimal.width / 2, decimal.y + decimal.height / 2});
    constexpr uint64_t start = 1'000'000'000;
    const Image first = window.grab(start);
    EXPECT_EQ(pixel(first, hex), color(ColorId::Highlight));
    const Image moving = window.grab(start + 28'000'000);
    EXPECT_EQ(moving.pixel(static_cast<int>(decimal.right()), static_cast<int>(decimal.y + 6)),
              color(ColorId::Highlight));
    const Image after = window.grab(start + 200'000'000);
    EXPECT_EQ(driver.text("programmer-radix"), "10");
    EXPECT_EQ(pixel(after, decimal), color(ColorId::Highlight));
    EXPECT_EQ(pixel(after, hex), color(CalculatorColor::OperatorKey));
}


TEST(ProgrammerModeTest, ArithmeticUsesSharedGlyphsAndFlipHasNumericSubscripts)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setProgrammerMode();
    driver.layout();
    EXPECT_EQ(driver.text("programmer-key:SIGN"), "NEG");
    for (const auto& [key, name] : {std::pair{"÷", "divide"}, std::pair{"×", "multiply"},
                                    std::pair{"−", "minus"}, std::pair{"+", "plus"}, std::pair{"=", "equals"}}) {
        const auto* button = driver.find(std::string("programmer-key:") + key);
        ASSERT_NE(button, nullptr);
        const auto* glyph = dynamic_cast<const Icon*>(button->children().front().get());
        ASSERT_NE(glyph, nullptr);
        EXPECT_EQ(glyph->iconName(), name);
        EXPECT_DOUBLE_EQ(glyph->geometry().width, 16);
    }
    for (const auto& [key, number] : {std::pair{"FLIP8", "8"}, std::pair{"FLIP16", "16"}}) {
        const auto* button = driver.find(std::string("programmer-key:") + key);
        ASSERT_NE(button, nullptr);
        const auto* label = dynamic_cast<const Label*>(button->children().front().get());
        ASSERT_NE(label, nullptr);
        ASSERT_EQ(label->children().size(), 2u);
        const auto* word = dynamic_cast<const Label*>(label->children()[0].get());
        const auto* subscript = dynamic_cast<const Label*>(label->children()[1].get());
        ASSERT_NE(word, nullptr);
        ASSERT_NE(subscript, nullptr);
        EXPECT_EQ(word->text(), "flip");
        EXPECT_EQ(subscript->text(), number);
        EXPECT_GT(subscript->geometry().y, word->geometry().y);
    }
}

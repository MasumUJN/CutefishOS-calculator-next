// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "scenario.h"
#include "keypad.h"

#include "ui/label.h"

#include <cmath>
#include <initializer_list>
#include <gtest/gtest.h>

TEST(ScientificModeTest, NativeMenuAndScientificKeypad)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    EXPECT_TRUE(scenario.app().keypad()->scientificButtons().empty());
    driver.chooseMenuItem("View", "Scientific");
    EXPECT_EQ(scenario.app().keypad()->scientificButtons().size(), 30u);
    EXPECT_EQ(driver.window().size(), CalculatorWindow::size(true));
    driver.click("key:sin");
    driver.click("key:3");
    driver.click("key:0");
    driver.click("key:)");
    driver.click("key:=");
    EXPECT_EQ(driver.text("expression"), "0.5");
    EXPECT_EQ(scenario.app().calculator().history().size(), 1u);
    EXPECT_EQ(driver.findAll("history:entry").size(), 0u);
    driver.chooseMenuItem("View", "Basic");
    EXPECT_EQ(driver.window().size(), CalculatorWindow::size());
}

TEST(ScientificModeTest, FunctionKeysCalculateAndStateSurvivesModeSwitch)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    for (const char* key : {"key:2", "key:+", "key:3"}) driver.click(key);
    driver.chooseMenuItem("View", "Scientific");
    for (const char* key : {"key:1", "key:2", "key:square", "key:="}) driver.click(key);
    EXPECT_EQ(driver.text("expression"), "144");
    driver.chooseMenuItem("View", "Basic");
    EXPECT_EQ(driver.text("expression"), "2+3");
}

TEST(ScientificModeTest, AppleFunctionGridAndSecondaryControls)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    driver.chooseMenuItem("View", "Scientific");
    ASSERT_EQ(scenario.app().keypad()->scientificButtons().size(), 30u);

    for (const char* key : {"key:5", "key:factorial", "key:="}) driver.click(key);
    EXPECT_EQ(driver.text("expression"), "120");
    driver.click("key:CLEAR");

    EXPECT_EQ(driver.text("key:2nd"), "2ⁿᵈ");
    for (const char* key : {"key:2nd", "key:sin", "key:0", "key:.", "key:5", "key:="}) driver.click(key);
    EXPECT_EQ(driver.text("expression"), "30");
    driver.click("key:CLEAR");

    for (const char* key : {"key:2", "key:ln", "key:8", "key:="}) driver.click(key);
    EXPECT_EQ(driver.text("expression"), "3");
    driver.click("key:CLEAR");

    for (const char* key : {"key:1", "key:2", "key:m+", "key:CLEAR", "key:mr", "key:="}) driver.click(key);
    EXPECT_EQ(driver.text("expression"), "12");
}


TEST(ScientificModeTest, NormalAndSecondaryLogAndPowerKeys)
{
    Scenario scenario(1.75);
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    const auto press = [&](std::initializer_list<const char*> keys) {
        for (const char* key : keys)
            ASSERT_TRUE(driver.click(key));
    };

    EXPECT_EQ(driver.text("key:ln"), "ln");
    EXPECT_EQ(driver.text("key:log"), "log₁₀");
    EXPECT_EQ(driver.text("key:exp"), "eˣ");
    EXPECT_EQ(driver.text("key:tenpow"), "10ˣ");

    press({"key:e", "key:ln", "key:="});
    EXPECT_EQ(driver.text("expression"), "1");
    press({"key:CLEAR", "key:1", "key:0", "key:0", "key:0", "key:log", "key:="});
    EXPECT_EQ(driver.text("expression"), "3");
    press({"key:CLEAR", "key:1", "key:exp", "key:="});
    EXPECT_NEAR(std::stold(driver.text("expression")), std::exp(1.0L), 1e-12L);
    press({"key:CLEAR", "key:3", "key:tenpow", "key:="});
    EXPECT_EQ(driver.text("expression"), "1,000");

    press({"key:2nd"});
    EXPECT_EQ(driver.text("key:ln"), "log_y");
    EXPECT_EQ(driver.text("key:log"), "log₂");
    EXPECT_EQ(driver.text("key:exp"), "yˣ");
    EXPECT_EQ(driver.text("key:tenpow"), "2ˣ");

    press({"key:2", "key:ln", "key:8", "key:="});
    EXPECT_EQ(driver.text("expression"), "3");
    press({"key:CLEAR", "key:8", "key:log", "key:="});
    EXPECT_EQ(driver.text("expression"), "3");
    press({"key:CLEAR", "key:3", "key:exp", "key:2", "key:="});
    EXPECT_EQ(driver.text("expression"), "8");
    press({"key:CLEAR", "key:4", "key:tenpow", "key:="});
    EXPECT_EQ(driver.text("expression"), "16");

    press({"key:2nd"});
    EXPECT_EQ(driver.text("key:exp"), "eˣ");
    EXPECT_EQ(driver.text("key:ln"), "ln");
}

TEST(ScientificModeTest, RandDisplaysAndReusesTheInsertedNumber)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);

    ASSERT_TRUE(driver.click("key:rand"));
    const auto standalone = std::stold(driver.text("expression"));
    EXPECT_GE(standalone, 0);
    EXPECT_LT(standalone, 1);

    for (const char* key : {"key:CLEAR", "key:3", "key:3", "key:+", "key:rand"})
        ASSERT_TRUE(driver.click(key));
    auto input = driver.text("expression");
    ASSERT_TRUE(input.starts_with("33+"));
    const auto sample = std::stold(input.substr(3));
    EXPECT_GE(sample, 0);
    EXPECT_LT(sample, 1);
    ASSERT_TRUE(driver.click("key:="));
    const auto result = driver.text("expression");
    EXPECT_NEAR(std::stold(result), 33 + sample, 1e-12L);
    ASSERT_EQ(scenario.app().calculator().history().size(), 1u);
    EXPECT_EQ(scenario.app().calculator().history().back().expression, input);

    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    ASSERT_TRUE(driver.click("history:row:0"));
    EXPECT_EQ(driver.text("expression"), input);
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("expression"), result);

    for (const char* key : {"key:CLEAR", "key:2", "key:×", "key:rand", "key:rand"})
        ASSERT_TRUE(driver.click(key));
    input = driver.text("expression");
    ASSERT_TRUE(input.starts_with("2×"));
    const auto factor = std::stold(input.substr(std::string_view("2×").size()));
    EXPECT_GE(factor, 0);
    EXPECT_LT(factor, 1);
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_NEAR(std::stold(driver.text("expression")), 2 * factor, 1e-12L);
}


TEST(ScientificModeTest, AngleKeyShowsTheDestinationAndStatusShowsRadians)
{
    Scenario scenario(1.75);
    auto& driver = scenario.driver;
    driver.chooseMenuItem("View", "Scientific");
    EXPECT_TRUE(scenario.app().degrees());
    EXPECT_EQ(driver.text("key:angle"), "Rad");
    EXPECT_FALSE(driver.shows("radians-indicator"));

    for (const char* key : {"key:sin", "key:3", "key:0", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("expression"), "0.5");

    ASSERT_TRUE(driver.click("key:angle"));
    EXPECT_FALSE(scenario.app().degrees());
    EXPECT_EQ(driver.text("key:angle"), "Deg");
    EXPECT_TRUE(driver.shows("radians-indicator"));
    EXPECT_EQ(driver.text("radians-indicator"), "Rad");
    EXPECT_EQ(driver.text("expression"), "0.5");

    for (const char* key : {"key:CLEAR", "key:sin", "key:pi", "key:÷", "key:2", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("expression"), "1");

    ASSERT_TRUE(driver.click("key:angle"));
    EXPECT_TRUE(scenario.app().degrees());
    EXPECT_EQ(driver.text("key:angle"), "Rad");
    EXPECT_FALSE(driver.shows("radians-indicator"));

    ASSERT_TRUE(driver.click("key:angle"));
    driver.chooseMenuItem("View", "Basic");
    EXPECT_FALSE(driver.shows("radians-indicator"));
    driver.chooseMenuItem("View", "Scientific");
    EXPECT_TRUE(scenario.app().degrees());
    EXPECT_EQ(driver.text("key:angle"), "Rad");
    EXPECT_FALSE(driver.shows("radians-indicator"));

    // Reopening the mode defaults to degrees. Recalling a recorded
    // calculation restores the unit it actually used.
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    ASSERT_TRUE(driver.click("history:row:0"));
    EXPECT_EQ(driver.text("expression"), "sin(π÷2)");
    EXPECT_FALSE(scenario.app().degrees());
    EXPECT_EQ(driver.text("key:angle"), "Deg");
    EXPECT_TRUE(driver.shows("radians-indicator"));
}


TEST(ScientificModeTest, MemoryRecallReplacesTheActiveNumber)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    const auto press = [&](std::initializer_list<const char*> keys) {
        for (const char* key : keys)
            ASSERT_TRUE(driver.click(key));
    };

    press({"key:5", "key:m+"});
    EXPECT_EQ(driver.text("expression"), "5");
    press({"key:CLEAR", "key:3", "key:mr"});
    EXPECT_EQ(driver.text("expression"), "5");
    press({"key:8"});
    EXPECT_EQ(driver.text("expression"), "8");

    press({"key:mr", "key:+", "key:8", "key:="});
    EXPECT_EQ(driver.text("expression"), "13");

    press({"key:CLEAR", "key:3", "key:+", "key:mr"});
    EXPECT_EQ(driver.text("expression"), "3+5");
    press({"key:8", "key:="});
    EXPECT_EQ(driver.text("expression"), "11");

    press({"key:CLEAR", "key:3", "key:+", "key:2", "key:mr", "key:mr"});
    EXPECT_EQ(driver.text("expression"), "3+5");
    press({"key:.", "key:8"});
    EXPECT_EQ(driver.text("expression"), "3+0.8");

    press({"key:CLEAR", "key:−", "key:3", "key:mr"});
    EXPECT_EQ(driver.text("expression"), "5");
    press({"key:mc", "key:mr"});
    EXPECT_EQ(driver.text("expression"), "5");
}


TEST(ScientificModeTest, ScientificFunctionKeysUseTheActiveOperand)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    struct Sample {
        std::initializer_list<const char*> keys;
        long double expected;
        bool second = false;
    };
    const Sample samples[] = {
        {{"2", "+", "3", "square"}, 11},
        {{"2", "+", "3", "SIGN"}, -1},
        {{"2", "+", "3", "SIGN", "SIGN"}, 5},
        {{"2", "+", "(", "3", "+", "4", ")", "square"}, 51},
        {{"2", "SIGN", "square"}, 4},
        {{"2", "+", "3", "cube"}, 29},
        {{"2", "+", "4", "reciprocal"}, 2.25L},
        {{"2", "+", "9", "sqrt"}, 5},
        {{"2", "+", "2", "7", "cbrt"}, 5},
        {{"2", "+", "3", "root", "2", "7"}, 5},
        {{"2", "+", "3", "^", "2"}, 11},
        {{"2", "+", "sin", "3", "0", ")"}, 2.5L},
        {{"6", "0", "cos"}, 0.5L},
        {{"4", "5", "tan"}, 1},
        {{"1", "sinh"}, std::sinh(1.0L)},
        {{"1", "cosh"}, std::cosh(1.0L)},
        {{"1", "tanh"}, std::tanh(1.0L)},
        {{"0", "cos"}, 90, true},
        {{"1", "tan"}, 45, true},
        {{"0", "sinh"}, 0, true},
        {{"1", "cosh"}, 0, true},
        {{"0", "tanh"}, 0, true},
        {{"3", "EE", "2"}, 300},
        {{"1", "0", "0", "÷", "5", "0", "%"}, 200},
        {{"2", "0", "0", "+", "1", "0", "%"}, 220},
    };
    bool second = false;
    for (const auto& sample : samples) {
        ASSERT_TRUE(driver.click("key:CLEAR"));
        if (sample.second != second) {
            ASSERT_TRUE(driver.click("key:2nd"));
            second = sample.second;
        }
        for (const char* key : sample.keys)
            ASSERT_TRUE(driver.click(std::string("key:") + key));
        ASSERT_TRUE(driver.click("key:="));
        ASSERT_FALSE(driver.shows("expression-error"));
        const auto displayed = driver.text("expression");
        long double value = 0;
        ASSERT_NO_THROW(value = std::stold(displayed));
        EXPECT_NEAR(value, sample.expected, 1e-12L);
    }
}

TEST(ScientificModeTest, InvalidEntryStaysEditableAndBlankEeDoesNothing)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    ASSERT_TRUE(driver.click("key:EE"));
    EXPECT_EQ(driver.text("expression"), "");
    for (const char* key : {"key:1", "key:÷", "key:0", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("expression"), "1÷0");
    EXPECT_TRUE(driver.shows("expression-error"));
    ASSERT_TRUE(driver.click("key:BACKSPACE"));
    EXPECT_FALSE(driver.shows("expression-error"));
    ASSERT_TRUE(driver.click("key:4"));
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("expression"), "0.25");
}


TEST(ScientificModeTest, ZeroDoesNotPadAnIntegerEntry)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    for (int i = 0; i < 8; ++i)
        ASSERT_TRUE(driver.click("key:0"));
    EXPECT_EQ(driver.text("expression"), "0");
    ASSERT_TRUE(driver.click("key:8"));
    EXPECT_EQ(driver.text("expression"), "8");
    for (const char* key : {"key:+", "key:0", "key:0", "key:.", "key:0", "key:0", "key:5"})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("expression"), "8+0.005");
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("expression"), "8.005");
    ASSERT_TRUE(driver.click("key:."));
    EXPECT_EQ(driver.text("expression"), "0.");
    ASSERT_TRUE(driver.click("key:."));
    EXPECT_EQ(driver.text("expression"), "0.");
}

TEST(ScientificModeTest, LogBaseUsesALatinSubscript)
{
    using cutefish::ui::Label;
    Scenario scenario(1.75);
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    ASSERT_TRUE(driver.click("key:2nd"));
    auto* log = driver.find("key:ln");
    auto* power = driver.find("key:^");
    ASSERT_NE(log, nullptr);
    ASSERT_NE(power, nullptr);
    const auto* logLabel = dynamic_cast<const Label*>(log->children().front().get());
    const auto* powerLabel = dynamic_cast<const Label*>(power->children().front().get());
    ASSERT_NE(logLabel, nullptr);
    ASSERT_NE(powerLabel, nullptr);
    ASSERT_EQ(logLabel->children().size(), 2u);
    ASSERT_EQ(powerLabel->children().size(), 2u);
    const auto* base = dynamic_cast<const Label*>(logLabel->children().back().get());
    const auto* exponent = dynamic_cast<const Label*>(powerLabel->children().back().get());
    ASSERT_NE(base, nullptr);
    ASSERT_NE(exponent, nullptr);
    EXPECT_EQ(base->text(), "y");
    EXPECT_EQ(exponent->text(), "y");
    EXPECT_GT(base->geometry().y, 0);
    EXPECT_LT(exponent->geometry().y, 0);
}


TEST(ScientificModeTest, PiIsDisplayedAndRetainedAboveTheResult)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    ASSERT_TRUE(driver.click("key:pi"));
    EXPECT_EQ(driver.text("expression"), "π");
    ASSERT_TRUE(driver.click("key:BACKSPACE"));
    EXPECT_EQ(driver.text("expression"), "");
    ASSERT_TRUE(driver.click("key:pi"));
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("completed-operation"), "π");
    EXPECT_EQ(driver.text("expression"), "3.14159265358979");
    ASSERT_TRUE(driver.click("key:2"));
    EXPECT_FALSE(driver.shows("completed-operation"));
    EXPECT_EQ(driver.text("expression"), "2");
}


TEST(ScientificModeTest, GroupsOperandIntegersWithoutRoundingOrGroupingExponents)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    scenario.app().setScientificMode(true);
    scenario.app().paste("log2(1000.12345)+pow(1234,2)+1.2345e−1234+123456789012345678901");
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("completed-operation"), "log2(1,000.12345)+pow(1,234, 2)+1.2345e−1234+123,456,789,012,345,678,901");
    ASSERT_EQ(scenario.app().calculator().history().size(), 1u);
    EXPECT_EQ(scenario.app().calculator().history().back().expression,
              "log2(1000.12345)+pow(1234,2)+1.2345e−1234+123456789012345678901");
}

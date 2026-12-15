// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "scenario.h"

#include "ui/label.h"
#include "ui/keys.h"
#include "ui/theme.h"

#include <gtest/gtest.h>

using namespace cutefish::ui;

static size_t historyCount(TestDriver& driver)
{
    return driver.findAll("history:entry").size();
}

static std::string newestHistoryEntry(TestDriver& driver, const char* name)
{
    const std::vector<Label*> entries = driver.findAll<Label>(name);
    return entries.empty() ? std::string() : entries.front()->text();
}

TEST(KeypadTest, KeypadCalculates)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    for (const char* key : {"key:7", "key:×", "key:8"})
        driver.click(key);
    EXPECT_EQ(driver.text("expression"), "7×8");
    driver.click("key:=");
    EXPECT_EQ(driver.text("expression"), "56");
    EXPECT_EQ(historyCount(driver), 1u);
    EXPECT_EQ(newestHistoryEntry(driver, "history:entry"), "7×8");
    EXPECT_EQ(newestHistoryEntry(driver, "history:result"), "56");

    driver.click("key:−");
    driver.click("key:6");
    driver.click("key:%");
    driver.click("key:=");
    EXPECT_EQ(driver.text("expression"), "52.64");

    driver.pressKey(KeyEvent{.key = key::BackSpace, .keycode = 14});
    EXPECT_EQ(driver.text("expression"), "52.6");
    driver.click("key:÷");
    driver.pressKey(KeyEvent{.key = key::BackSpace, .keycode = 14});
    EXPECT_EQ(driver.text("expression"), "52.6");

    // C and AC clear the display and leave past calculations in the sidebar.
    EXPECT_EQ(driver.text("key:CLEAR"), "C");
    driver.click("key:CLEAR");
    EXPECT_EQ(driver.text("expression"), "");
    EXPECT_EQ(historyCount(driver), 2u);
    EXPECT_EQ(driver.text("key:CLEAR"), "AC");
    driver.click("key:CLEAR");
    EXPECT_EQ(historyCount(driver), 2u);
    EXPECT_EQ(driver.text("key:CLEAR"), "AC");
    driver.click("key:4");
    EXPECT_EQ(driver.text("key:CLEAR"), "C");
    driver.pressKey(KeyEvent{.key = key::BackSpace, .keycode = 14});
    EXPECT_EQ(driver.text("key:CLEAR"), "AC");

    // An expression with no result stays as it is.
    for (const char* key : {"key:1", "key:÷", "key:0", "key:="})
        driver.click(key);
    EXPECT_EQ(driver.text("expression"), "1÷0");
    EXPECT_EQ(historyCount(driver), 2u);
}

TEST(KeypadTest, BackspaceAndMacStyleSignPosition)
{
    Scenario scenario;
    TestDriver& driver = scenario.driver;
    ASSERT_TRUE(driver.click("calculator-history-toggle"));
    for (const char* key : {"key:3", "key:2"})
        driver.click(key);
    driver.click("key:BACKSPACE");
    EXPECT_EQ(driver.text("expression"), "3");
    driver.click("key:SIGN");
    driver.click("key:×");
    driver.click("key:2");
    driver.click("key:=");
    EXPECT_EQ(newestHistoryEntry(driver, "history:entry"), "−3×2");
    EXPECT_EQ(newestHistoryEntry(driver, "history:result"), "-6");
    EXPECT_EQ(driver.text("expression"), "-6");
}

TEST(KeypadTest, KeypadWorksInEitherTheme)
{
    for (const bool dark : {false, true}) {
        Theme::setCurrent(dark ? Theme::dark() : Theme::light());
        Scenario scenario(1.5);
        scenario.driver.click("key:1");
        EXPECT_EQ(scenario.driver.text("expression"), "1") << dark;
    }
    Theme::setCurrent(Theme::light());
}


TEST(KeypadTest, DivisionByZeroLeavesTheInputEditable)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    for (const char* key : {"key:1", "key:÷", "key:0", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("expression"), "1÷0");
    EXPECT_EQ(driver.text("expression-error"), "Cannot divide by zero");
    ASSERT_TRUE(driver.click("key:BACKSPACE"));
    EXPECT_FALSE(driver.shows("expression-error"));
    ASSERT_TRUE(driver.click("key:2"));
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("expression"), "0.5");
}


TEST(KeypadTest, KeepsTheOperationForEqualsAndReplacesItAfterEditing)
{
    Scenario scenario;
    auto& driver = scenario.driver;
    for (const char* key : {"key:2", "key:+", "key:3", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("completed-operation"), "2+3");
    EXPECT_EQ(driver.text("expression"), "5");
    ASSERT_TRUE(driver.click("key:="));
    EXPECT_EQ(driver.text("completed-operation"), "5+3");
    EXPECT_EQ(driver.text("expression"), "8");
    ASSERT_TRUE(driver.click("key:×"));
    EXPECT_FALSE(driver.shows("completed-operation"));
    for (const char* key : {"key:2", "key:="})
        ASSERT_TRUE(driver.click(key));
    EXPECT_EQ(driver.text("completed-operation"), "8×2");
    EXPECT_EQ(driver.text("expression"), "16");
    ASSERT_TRUE(driver.click("key:CLEAR"));
    EXPECT_FALSE(driver.shows("completed-operation"));
}

TEST(KeypadTest, GroupsDigitsWhileTypingWithoutChangingTheExpression)
{
    for (bool scientific : {false, true}) {
        Scenario scenario;
        scenario.app().setScientificMode(scientific);
        auto& driver = scenario.driver;
        for (const char* key : {"key:1", "key:2", "key:3", "key:4"})
            ASSERT_TRUE(driver.click(key));
        EXPECT_EQ(driver.text("expression"), "1,234");
        EXPECT_EQ(scenario.app().expression(), "1234");
        ASSERT_TRUE(driver.click("key:BACKSPACE"));
        EXPECT_EQ(driver.text("expression"), "123");
        ASSERT_TRUE(driver.click("key:4"));
        ASSERT_TRUE(driver.click("key:+"));
        ASSERT_TRUE(driver.click("key:1"));
        ASSERT_TRUE(driver.click("key:="));
        EXPECT_EQ(driver.text("expression"), "1,235");
    }
}

TEST(KeypadTest, DecimalPlacesRoundOnlyTheCompletedDisplay)
{
    for (bool scientific : {false, true}) {
        Scenario scenario;
        auto& driver = scenario.driver;
        scenario.app().setScientificMode(scientific);
        scenario.app().setDecimalPlaces(2);
        for (const char* key : {"key:2", "key:÷", "key:3", "key:="})
            ASSERT_TRUE(driver.click(key));
        EXPECT_EQ(driver.text("expression"), "0.67");
        EXPECT_EQ(driver.text("completed-operation"), "2÷3");
        scenario.app().setDecimalPlaces(0);
        EXPECT_EQ(driver.text("expression"), "1");
        scenario.app().setDecimalPlaces(2);
        for (const char* key : {"key:×", "key:3", "key:="})
            ASSERT_TRUE(driver.click(key));
        EXPECT_EQ(driver.text("expression"), "2");
    }
}

// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calculatorwindow.h"
#include "colors.h"
#include "expressionfield.h"
#include "historyview.h"
#include "icons.h"
#include "keypad.h"

#include "ui/application.h"
#include "ui/icon.h"
#include "ui/label.h"
#include "ui/test_input.h"
#include "ui/test_driver.h"
#include "ui/theme.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace cutefish::ui;

static RectF windowRect(const View* view)
{
    const PointF topLeft = view->mapToWindow({});
    return {topLeft.x, topLeft.y, view->geometry().width, view->geometry().height};
}

static PointF center(const View* view)
{
    const RectF rect = windowRect(view);
    return {rect.x + rect.width / 2, rect.y + rect.height / 2};
}

namespace {

struct Fixture
{
    explicit Fixture(double scale = 1, SizeF size = CalculatorWindow::size(false, true))
    {
        window.window().setScale(scale);
        window.setHistoryVisible(true);
        window.window().resize(size);
        window.window().show();
        layout();
    }

    void layout() { window.window().grab(); }

    void click(const std::string& key)
    {
        KeypadButton* button = window.keypad()->button(key);
        ASSERT_NE(button, nullptr) << key;
        TestInput::click(window.window(), center(button));
        layout();
    }

    std::string text() const { return window.expression(); }

    CalculatorWindow window;
};

} // namespace

TEST(LayoutTest, BasicMatchesStockDimensions)
{
    CalculatorWindow window;
    EXPECT_EQ(window.window().size(), (SizeF{280, 501}));
}

TEST(LayoutTest, HistorySurfaceContinuesThroughToolbar)
{
    Fixture fixture(1.75);
    const Image frame = fixture.window.window().grab();
    const int x = int((CalculatorWindow::HistoryWidth - 12) * 1.75);
    EXPECT_EQ(frame.pixel(x, 8), color(CalculatorColor::HistoryBackground));
    EXPECT_EQ(frame.pixel(x, 100), color(CalculatorColor::HistoryBackground));
    EXPECT_EQ(frame.pixel(0, 0).a, 0);
    EXPECT_EQ(frame.pixel(frame.width() - 1, 0).a, 0);
    TestDriver driver(fixture.window.window(), [](const std::string& message) { ADD_FAILURE() << message; });
    const auto* history = driver.find("calculator-history-toggle");
    const auto* mode = driver.find("calculator-mode-selector");
    ASSERT_NE(history, nullptr);
    ASSERT_NE(mode, nullptr);
    EXPECT_EQ(history->geometry().size(), (SizeF{30, 30}));
    EXPECT_EQ(mode->geometry().size(), history->geometry().size());
    const RectF modeFrame = windowRect(mode);
    EXPECT_DOUBLE_EQ(modeFrame.y, 5);
    EXPECT_DOUBLE_EQ(fixture.window.window().size().width - modeFrame.right(), modeFrame.y);
    const Rect historyInk = TestInput::inkRect(*history->children().front(), 1.75);
    const Rect modeInk = TestInput::inkRect(*mode->children().front(), 1.75);
    EXPECT_GT(historyInk.height, 0);
    EXPECT_NEAR(historyInk.height, modeInk.height, 1);
    EXPECT_NEAR(historyInk.width, modeInk.width, 1);
}

TEST(LayoutTest, Layout)
{
    for (const double scale : {1.0, 1.5, 2.0}) {
        for (const SizeF size : {CalculatorWindow::size(false, true)}) {
            Fixture fixture(scale, size);

            const RectF keypad = windowRect(fixture.window.keypad());
            EXPECT_EQ(keypad.bottom(), size.height);
            const double calculatorWidth = size.width - CalculatorWindow::HistoryWidth;
            EXPECT_EQ(keypad.width, calculatorWidth);
            EXPECT_DOUBLE_EQ(keypad.height, Keypad::fittingHeight(calculatorWidth));

            const RectF expression = windowRect(fixture.window.expressionField());
            EXPECT_EQ(expression.bottom(), keypad.y);
            EXPECT_NEAR(expression.height, CalculatorWindow::ExpressionHeight, 0.5);
            EXPECT_EQ(expression.width, calculatorWidth);
            EXPECT_EQ(expression.x, CalculatorWindow::HistoryWidth);
            const RectF history = windowRect(fixture.window.history());
            EXPECT_EQ(history.y, CalculatorWindow::HeaderHeight);
            EXPECT_EQ(history.x, 0);
            EXPECT_EQ(history.width, CalculatorWindow::HistoryWidth);
            EXPECT_EQ(history.bottom(), size.height);

            // Four columns and five rows of round keys, evenly spaced and centred.
            const auto& buttons = fixture.window.keypad()->buttons();
            ASSERT_EQ(buttons.size(), 20u);
            const RectF first = windowRect(buttons[0]);
            const RectF last = windowRect(buttons[19]);
            const double gap = windowRect(buttons[1]).x - first.right();
            EXPECT_GT(gap, 0);
            for (size_t i = 0; i < buttons.size(); ++i) {
                const RectF cell = windowRect(buttons[i]);
                EXPECT_DOUBLE_EQ(cell.width, first.width) << i;
                EXPECT_DOUBLE_EQ(cell.height, cell.width) << i;
                if (i % 4 != 0)
                    EXPECT_NEAR(cell.x - windowRect(buttons[i - 1]).right(), gap, 1e-9) << i;
                if (i >= 4)
                    EXPECT_NEAR(cell.y - windowRect(buttons[i - 4]).bottom(), gap, 1e-9) << i;
            }
            EXPECT_NEAR(first.x - keypad.x, keypad.right() - last.right(), 1e-9);
            EXPECT_NEAR(first.y - keypad.y, keypad.bottom() - last.bottom(), 1e-9);
            EXPECT_GE(first.x - keypad.x, gap);
            EXPECT_GE(first.y - keypad.y, gap);

            // The plates, as painted, differ by at most a device pixel.
            int smallest = INT32_MAX;
            int largest = 0;
            for (KeypadButton* button : buttons) {
                const Rect ink = TestInput::inkRect(*button, scale);
                smallest = std::min(smallest, ink.width);
                largest = std::max(largest, ink.width);
            }
            EXPECT_LE(largest - smallest, 1) << scale;
        }
    }
}

TEST(LayoutTest, ScientificKeypadExpandsToTenColumnsAndResizesKeys)
{
    for (double scale : {1.0, 1.5, 1.75, 2.0}) {
        Fixture fixture(scale);
        const double basicWidth = fixture.window.window().size().width;
        const double basicDiameter = windowRect(fixture.window.keypad()->button("7")).width;
        fixture.window.setScientificMode(true);
        fixture.window.press("2nd");
        fixture.layout();
        const auto* keypad = fixture.window.keypad();
        ASSERT_EQ(keypad->scientificButtons().size(), 30u);
        EXPECT_EQ(keypad->columns(), 10);
        EXPECT_EQ(fixture.window.window().size().width, 720 + CalculatorWindow::HistoryWidth);
        EXPECT_GT(fixture.window.window().size().width, basicWidth);
        const RectF tile = windowRect(keypad->button("sin"));
        EXPECT_LT(tile.height, basicDiameter);
        EXPECT_GT(tile.width / tile.height, 1.15);
        for (size_t row = 0; row < 5; ++row) {
            std::vector<KeypadButton*> keys;
            for (size_t col = 0; col < 6; ++col)
                keys.push_back(keypad->scientificButtons()[row * 6 + col]);
            for (size_t col = 0; col < 4; ++col)
                keys.push_back(keypad->buttons()[row * 4 + col]);
            for (size_t col = 1; col < keys.size(); ++col)
                EXPECT_GE(windowRect(keys[col]).x - windowRect(keys[col - 1]).right(), 3);
        }
        for (const auto* key : {"sqrt", "cbrt", "root", "ln", "log", "exp", "tenpow", "sinh", "cosh", "tanh"}) {
            const auto* button = keypad->button(key);
            const auto* label = dynamic_cast<const Label*>(button->children().front().get());
            ASSERT_NE(label, nullptr);
            EXPECT_LE(label->sizeHint().width, button->geometry().width * 0.80);
            EXPECT_GE(label->sizeHint().height, 17);
        }
    }
}

TEST(LayoutTest, ScientificKeyCapsulesHaveClearCornersAndDistinctGroups)
{
    Theme::setCurrent(Theme::dark());
    for (const double scale : {1.0, 1.75, 2.0}) {
        Fixture fixture(scale);
        fixture.window.setScientificMode(true);
        const Image frame = fixture.window.window().grab();
        const auto sample = [&](const char* key, double x, double y) {
            const RectF rect = windowRect(fixture.window.keypad()->button(key));
            return frame.pixel(int((rect.x + x * rect.width) * scale), int((rect.y + y * rect.height) * scale));
        };
        const Color background = color(CalculatorColor::WindowBackground);
        for (const auto* key : {"sqrt", "7", Keypad::Clear, "÷"}) {
            EXPECT_EQ(sample(key, 0.055, 0.17), background) << key << " at " << scale;
            EXPECT_EQ(sample(key, 0.055, 0.83), background) << key << " at " << scale;
            EXPECT_NE(sample(key, 0.055, 0.50), background) << key << " at " << scale;
        }
        EXPECT_LT(sample("sqrt", 0.18, 0.50).g, sample("7", 0.18, 0.50).g);
        EXPECT_LT(sample("7", 0.18, 0.50).g, sample(Keypad::Clear, 0.18, 0.50).g);
        const Color divide = sample("÷", 0.18, 0.50);
        EXPECT_GT(divide.b, divide.g);
    }
    Theme::setCurrent(Theme::light());
}

TEST(LayoutTest, LabelsCentredOnKeys)
{
    for (const double scale : {1.0, 1.5}) {
        Fixture fixture(scale);
        for (KeypadButton* button : fixture.window.keypad()->buttons()) {
            const RectF cell = windowRect(button);
            ASSERT_EQ(button->children().size(), 1u);
            View* content = button->children().front().get();
            const RectF rect = windowRect(content);
            EXPECT_NEAR(rect.x + rect.width / 2, cell.x + cell.width / 2, 0.01) << button->name();
            EXPECT_NEAR(rect.y + rect.height / 2, cell.y + cell.height / 2, 0.01) << button->name();

            // The glyphs' ink, not only their box, within a device pixel of the middle
            // across; digits down as well, the other signs sitting where the font puts them.
            const Rect ink = TestInput::inkRect(*content, scale);
            ASSERT_GT(ink.width, 0) << button->name();
            const std::string& name = button->name();
            // The font draws a 1 and AC left of the middle of their advance.
            if (name != "key:1" && name != "key:CLEAR")
                EXPECT_NEAR((ink.x + ink.width / 2.0) / scale, rect.width / 2, 1 / scale) << name;
            if (name.size() == 5 && name[4] >= '0' && name[4] <= '9')
                EXPECT_NEAR((ink.y + ink.height / 2.0) / scale, rect.height / 2, 1) << name;
        }

        // C, once there is an expression to clear: centred both ways, as a capital.
        fixture.click("1");
        View* clear = fixture.window.keypad()->button(Keypad::Clear)->children().front().get();
        const Rect ink = TestInput::inkRect(*clear, scale);
        const RectF rect = clear->geometry();
        EXPECT_NEAR((ink.x + ink.width / 2.0) / scale, rect.width / 2, 1 / scale) << scale;
        EXPECT_NEAR((ink.y + ink.height / 2.0) / scale, rect.height / 2, 1) << scale;
    }
}

TEST(LayoutTest, RadiansIndicatorStaysInTheLowerLeftClearOfTheExpression)
{
    for (double scale : {1.0, 1.75, 2.0}) {
        Fixture fixture(scale);
        fixture.window.setScientificMode(true);
        fixture.window.setDegrees(false);
        fixture.window.paste(std::string(70, '7'));
        fixture.layout();
        TestDriver driver(fixture.window.window(), [](const std::string& message) { ADD_FAILURE() << message; });
        ASSERT_TRUE(driver.shows("radians-indicator"));
        const RectF display = driver.frame("expressionRow");
        const RectF indicator = driver.frame("radians-indicator");
        const RectF clip = windowRect(fixture.window.expressionField()->label()->parent());
        EXPECT_DOUBLE_EQ(indicator.x, display.x + Theme::current().largeSpacing);
        EXPECT_DOUBLE_EQ(indicator.bottom(), display.bottom() - Theme::current().smallSpacing);
        EXPECT_LT(indicator.right(), clip.x);
        EXPECT_DOUBLE_EQ(clip.right(), display.right() - Theme::current().largeSpacing);
    }
}

TEST(LayoutTest, ExpressionStaysOnTheRightEdge)
{
    for (const double scale : {1.0, 1.5, 1.75, 2.0}) {
        Fixture fixture(scale);
        const RectF row = windowRect(fixture.window.expressionField());
        auto* label = fixture.window.expressionField()->label();
        const double end = row.right() - Theme::current().largeSpacing - ExpressionField::RightInset;

        for (const char* key : {"1", "2", "3", "+", "4", "5", "×", "6"}) {
            fixture.click(key);
            EXPECT_DOUBLE_EQ(windowRect(label).right(), end) << scale << " " << fixture.text();
            EXPECT_EQ(label->shownText(), fixture.text());
            const Rect ink = TestInput::inkRect(*label, scale);
            EXPECT_LE((ink.x + ink.width) / scale, label->geometry().width + 1 / scale);
        }
    }
}

TEST(LayoutTest, CompletedOperationFitsAboveTheResult)
{
    for (double scale : {1.0, 1.5, 1.75, 2.0}) {
        for (bool scientific : {false, true}) {
            Fixture fixture(scale);
            fixture.window.setScientificMode(scientific);
            fixture.window.paste("38670÷50000");
            fixture.click("=");
            fixture.layout();
            TestDriver driver(fixture.window.window(), [](const std::string& message) { ADD_FAILURE() << message; });
            EXPECT_EQ(driver.text("completed-operation"), "38,670÷50,000");
            EXPECT_EQ(driver.text("expression"), "0.7734");
            const RectF operation = driver.frame("completed-operation");
            const RectF result = driver.frame("expression");
            EXPECT_DOUBLE_EQ(operation.right(), result.right());
            EXPECT_LE(operation.bottom(), result.y + 1e-6);
            EXPECT_GE(operation.y, CalculatorWindow::HeaderHeight);
        }
    }
}

TEST(LayoutTest, LongNumbersRetainTheCompleteLastDigit)
{
    std::string input;
    for (int i = 0; i < 20; ++i)
        input += "123464566054864545646465";
    input += '8';
    for (const double scale : {1.0, 1.5, 1.75, 2.0}) {
        for (const bool scientific : {false, true}) {
            Fixture fixture(scale);
            fixture.window.setScientificMode(scientific);
            fixture.layout();
            auto* field = fixture.window.expressionField();
            const RectF display = windowRect(field);
            const RectF clip = windowRect(field->label()->parent());
            const int clipEnd = int(std::floor(clip.right() * scale));
            const int marginSample = int((display.right() - 2) * scale);
            const auto inkAtEnd = [&](const Image& frame) {
                int rightmost = -1;
                int top = frame.height(), bottom = 0;
                for (int x = clipEnd + 1; x >= clipEnd - int(10 * scale); --x) {
                    for (int y = int(std::ceil(display.y * scale)); y < int(display.bottom() * scale); ++y) {
                        if (frame.pixel(x, y) == frame.pixel(marginSample, y))
                            continue;
                        rightmost = std::max(rightmost, x);
                        top = std::min(top, y);
                        bottom = std::max(bottom, y);
                    }
                }
                return Rect{rightmost, top, 0, bottom - top + 1};
            };

            fixture.window.paste("8");
            const Rect isolated = inkAtEnd(fixture.window.window().grab());
            ASSERT_GE(isolated.x, clipEnd - int(10 * scale));
            EXPECT_GT(isolated.height, 0);
            fixture.window.press(Keypad::Clear);
            fixture.window.paste(input);
            const Image frame = fixture.window.window().grab();
            ASSERT_EQ(fixture.text(), input);
            const auto shown = field->label()->shownText();
            EXPECT_NE(shown.find("…"), std::string::npos);
            EXPECT_TRUE(shown.ends_with('8'));
            EXPECT_LT(shown.size(), input.size());
            EXPECT_DOUBLE_EQ(windowRect(field->label()).right(), clip.right() - ExpressionField::RightInset);

            const Rect suffix = inkAtEnd(frame);
            EXPECT_NEAR(suffix.x, isolated.x, 1) << scale << " scientific=" << scientific;
            EXPECT_EQ(suffix.y, isolated.y) << scale << " scientific=" << scientific;
            EXPECT_EQ(suffix.height, isolated.height) << scale << " scientific=" << scientific;
            EXPECT_LT(suffix.x, clipEnd - 1) << scale << " scientific=" << scientific;
        }
    }
}

TEST(LayoutTest, SignsKeepTheTextOnItsLine)
{
    // × and ÷ come from a fallback font with taller metrics; the digits stay put.
    for (const double scale : {1.0, 1.5, 1.75}) {
        Fixture fixture(scale);
        View* label = fixture.window.expressionField()->label();
        const auto inkTop = [&] {
            const Rect ink = TestInput::inkRect(*label, scale);
            return windowRect(label).y * scale + ink.y;
        };
        const auto inkBottom = [&] {
            const Rect ink = TestInput::inkRect(*label, scale);
            return windowRect(label).y * scale + ink.y + ink.height;
        };
        fixture.click("1");
        fixture.click("2");
        const double top = inkTop();
        const double bottom = inkBottom();
        for (const char* key : {"×", "÷", "+", "−"}) {
            fixture.click(key);
            EXPECT_NEAR(inkTop(), top, 0.01) << scale << " " << key;
            EXPECT_NEAR(inkBottom(), bottom, 0.01) << scale << " " << key;
            fixture.window.press(Keypad::Backspace);
            fixture.layout();
        }
    }
}

TEST(LayoutTest, HistoryScrollsToTheLatest)
{
    Fixture fixture;
    for (int i = 1; i <= 12; ++i) {
        fixture.click(std::to_string(i % 10));
        fixture.click("+");
        fixture.click("1");
        fixture.click("=");
        fixture.click(Keypad::Clear);
    }
    HistoryView* history = fixture.window.history();
    EXPECT_EQ(history->count(), 12u);
    EXPECT_GT(history->contentSize().height, history->geometry().height);
    EXPECT_DOUBLE_EQ(history->scrollPosition().y, 0);
    TestDriver driver(fixture.window.window(), [](const std::string& error) { ADD_FAILURE() << error; });
    const auto entries = driver.findAll<Label>("history:entry");
    ASSERT_EQ(entries.size(), 12u);
    EXPECT_EQ(entries.front()->text(), "2+1");
}

TEST(LayoutTest, HistoryStartsAtTheTopWithExpressionAndResult)
{
    Fixture fixture(1.75);
    for (const char* key : {"1", "+", "2", "="})
        fixture.click(key);
    TestDriver driver(fixture.window.window(), [](const std::string& message) { ADD_FAILURE() << message; });
    const RectF area = windowRect(fixture.window.history());
    const RectF heading = driver.frame("history:day");
    const RectF expression = driver.frame("history:entry");
    const RectF result = driver.frame("history:result");
    EXPECT_LT(heading.y - area.y, 15);
    EXPECT_LE(heading.bottom(), expression.y);
    EXPECT_LE(expression.bottom(), result.y);
    EXPECT_EQ(expression.x, result.x);
    EXPECT_EQ(driver.text("history:entry"), "1+2");
    EXPECT_EQ(driver.text("history:result"), "3");
}

TEST(LayoutTest, HistorySidebarShowsAllAvailableRows)
{
    Fixture fixture(1.5);
    for (int i = 1; i <= 5; ++i) {
        fixture.click(std::to_string(i));
        fixture.click("+");
        fixture.click("1");
        fixture.click("=");
        fixture.click(Keypad::Clear);
    }
    HistoryView* history = fixture.window.history();
    const RectF area = windowRect(history);
    View* rows = history->contentView();
    ASSERT_EQ(rows->children().size(), 5u);
    int inside = 0;
    for (const auto& child : rows->children()) {
        const RectF entry = windowRect(child.get());
        if (entry.y >= area.y && entry.bottom() <= area.bottom())
            ++inside;
        else
            ADD_FAILURE() << "History entry should be visible in the sidebar";
    }
    EXPECT_EQ(inside, rows->children().size());
}

TEST(LayoutTest, EqualsKeyGreysWhenInactive)
{
    Fixture fixture(1.5);
    Window& window = fixture.window.window();
    const int width = int(window.size().width);
    const int height = int(window.size().height);
    // Inside a plate, clear of its rim and its label; and an empty spot above the history.
    const auto plate = [&](const std::string& key) {
        const RectF rect = windowRect(fixture.window.keypad()->button(key));
        return window.grab().pixel(int((rect.x + rect.width * 0.3) * 1.5), int((rect.y + rect.height * 0.7) * 1.5));
    };
    const auto background = [&] { return window.grab().pixel(30, 90); };

    TestInput::configure(window, width, height, {.activated = true});
    fixture.layout();
    EXPECT_EQ(plate("7"), color(CalculatorColor::Key));
    EXPECT_EQ(plate(Keypad::Clear), color(CalculatorColor::OperatorKey));
    EXPECT_EQ(plate("="), color(CalculatorColor::AccentKey));
    const Color active = background();

    TestInput::configure(window, width, height, {.activated = false});
    fixture.layout();
    EXPECT_EQ(plate("7"), color(CalculatorColor::Key));
    EXPECT_EQ(plate("×"), color(CalculatorColor::InactiveAccentKey));
    EXPECT_EQ(plate("="), color(CalculatorColor::InactiveAccentKey));
    EXPECT_EQ(background(), active);

    TestInput::configure(window, width, height, {.activated = true});
    fixture.layout();
    EXPECT_EQ(plate("7"), color(CalculatorColor::Key));
    EXPECT_EQ(plate("="), color(CalculatorColor::AccentKey));
}

TEST(LayoutTest, LayoutIsStable)
{
    TestInput::setVerifiesLayout(true);
    {
        Fixture fixture(1.25);
        for (const char* key : {"1", "+", "2", "=", Keypad::Clear})
            fixture.click(key);
    }
    EXPECT_EQ(TestInput::layoutMismatches(), 0);
    TestInput::setVerifiesLayout(false);
}

TEST(LayoutTest, Themes)
{
    for (const bool dark : {false, true}) {
        Theme::setCurrent(dark ? Theme::dark() : Theme::light());
        const Color background = color(CalculatorColor::WindowBackground);
        EXPECT_EQ(background, (dark ? Color{32, 36, 44, 255} : Color{234, 238, 242, 255}));
        EXPECT_NE(color(CalculatorColor::KeyHovered), color(CalculatorColor::Key));
        EXPECT_NE(color(CalculatorColor::KeyPressed), color(CalculatorColor::KeyHovered));
        EXPECT_NE(color(CalculatorColor::OperatorKeyHovered), color(CalculatorColor::OperatorKey));
        EXPECT_NE(color(CalculatorColor::OperatorKeyPressed), color(CalculatorColor::OperatorKeyHovered));
        EXPECT_NE(color(CalculatorColor::AccentKeyPressed), color(CalculatorColor::AccentKeyHovered));
    }
    Theme::setCurrent(Theme::light());
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    Application application(argc, argv, Application::Platform::Headless);

    // The ink checks depend on the face; the machine's own sans-serif varies.
    Theme theme = Theme::current();
    theme.fontFamily = "Inter";
    Theme::setCurrent(theme);

    for (const auto& [name, svg] : embeddedIcons())
        Icon::registerGlyph(std::string(name), std::string(svg));
    return RUN_ALL_TESTS();
}

// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

// Renders the window headless with a few calculations, with its layout:
//   calculator-capture DIR [SCALE [dark]]
#include "calculatorwindow.h"
#include "icons.h"
#include "keypad.h"

#include "ui/application.h"
#include "ui/icon.h"
#include "ui/test_driver.h"
#include "ui/test_input.h"
#include "ui/theme.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace cutefish;

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s DIR [SCALE [dark]]\n", argv[0]);
        return 1;
    }
    const std::string directory = argv[1];
    const double scale = argc > 2 ? std::atof(argv[2]) : 1.5;
    const bool dark = argc > 3 && std::string(argv[3]) == "dark";
    std::filesystem::create_directories(directory);

    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    for (const auto& [name, svg] : embeddedIcons())
        ui::Icon::registerGlyph(std::string(name), std::string(svg));
    ui::Theme::setCurrent(dark ? ui::Theme::dark() : ui::Theme::light());
    CalculatorWindow window;
    window.window().setScale(scale);
    window.window().show();
    const std::string name = directory + "/calculator" + (dark ? "-dark" : "");
    window.window().grab().savePng(name + "-empty.png");
    for (const char* key : {"7", "+", "8", "=", "3", "8", "6", "7", "0", "÷", "5", "0", "0", "0", "0", "="})
        window.press(key);
    window.window().grab().savePng(name + "-basic-operation.png");
    for (const char* key : {"1", "÷", "3", "="})
        window.press(key);
    for (const char* key : {"2", "+", "3"})
        window.press(key);
    window.window().grab().savePng(name + "-history-closed.png");
    bool captureFailed = false;
    ui::TestDriver driver(window.window(), [&](const std::string& error) {
        std::fprintf(stderr, "%s\n", error.c_str());
        captureFailed = true;
    });
    driver.layout();
    if (window.historyVisible() || !driver.click("calculator-history-toggle") || !window.historyVisible())
        return 1;
    window.window().grab().savePng(name + ".png");
    if (!driver.click("history:row:1") || driver.countShown("history:delete") != 1) {
        std::fprintf(stderr, "Selecting the second calculation did not show its actions.\n");
        return 1;
    }
    window.window().grab().savePng(name + "-history-selected.png");
    if (!driver.click("expressionRow") || driver.countShown("history:delete") != 0)
        return 1;
    window.window().grab().savePng(name + "-history-deselected.png");
    if (!driver.click("history:row:1") || !driver.click("history:delete") || driver.showsText("0.7734"))
        return 1;
    window.window().grab().savePng(name + "-history-after-delete.png");
    driver.click("calculator-history-toggle");
    ui::TestInput::leavePointer(window.window());
    window.window().grab().savePng(name + "-history-hidden.png");
    std::ofstream(name + ".txt") << window.window().layoutDump();
    window.setScientificMode(true);
    window.window().grab().savePng(name + "-scientific-empty.png");
    for (const char* key : {"sin", "3", "0", ")", "="})
        window.press(key);
    window.window().grab().savePng(name + "-scientific.png");
    for (const char* key : {Keypad::Clear, "angle", "sin", "pi", "÷", "2", "="})
        window.press(key);
    window.window().grab().savePng(name + "-scientific-radians.png");
    window.press("angle");
    for (const char* key : {Keypad::Clear, "pi", "="})
        window.press(key);
    window.window().grab().savePng(name + "-scientific-pi.png");
    for (const char* key : {Keypad::Clear, "3", "3", "+", "rand"})
        window.press(key);
    window.window().grab().savePng(name + "-scientific-random.png");
    for (const char* key : {Keypad::Clear, "e", "="})
        window.press(key);
    window.press("2nd");
    window.window().grab().savePng(name + "-scientific-secondary.png");
    window.press(Keypad::Clear);
    window.paste("123464566054864545646465465465465465465465465465465465465465465468");
    window.window().grab().savePng(name + "-scientific-long-number.png");
    if (ui::Window* popup = window.openModeMenu())
        popup->grab().savePng(directory + "/calculator-mode-menu.png");
    window.closeModeMenu();
    std::ofstream(name + "-scientific.txt") << window.window().layoutDump();
    window.setConvertMode();
    for (const char* key : {"1", "4", "3"})
        window.press(key);
    window.window().grab().savePng(name + "-convert.png");
    if (!driver.click("convert-category"))
        return 1;
    for (auto it = app.windows().rbegin(); it != app.windows().rend(); ++it) {
        ui::Window* popup = *it;
        if (popup->isPopup() && popup->parentWindow() == &window.window() && !popup->isHidden()) {
            popup->grab().savePng(name + "-convert-categories.png");
            break;
        }
    }
    if (!driver.choosePopupItem("Speed"))
        return 1;
    window.setProgrammerMode();
    for (const char* key : {"1", "F", "3", "0", "8"})
        window.press(key);
    if (!driver.click("programmer-table:Unicode"))
        return 1;
    ui::TestInput::leavePointer(window.window());
    window.window().grab().savePng(name + "-programmer.png");
    if (!driver.click("programmer-binary-toggle"))
        return 1;
    ui::TestInput::leavePointer(window.window());
    window.window().grab().savePng(name + "-programmer-compact.png");
    for (bool scientific : {false, true}) {
        window.setScientificMode(scientific);
        window.setDecimalPlaces(2);
        for (const char* key : {Keypad::Clear, "1", "2", "3", "4", "÷", "3", "="})
            window.press(key);
        window.window().grab().savePng(name + (scientific ? "-decimal-scientific.png" : "-decimal-basic.png"));
    }
    window.setScientificMode(false);
    window.setHistoryVisible(true);
    window.window().grab().savePng(name + "-newest-history.png");
    return captureFailed ? 1 : 0;
}

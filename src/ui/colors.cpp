// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "colors.h"

#include "ui/theme.h"

using namespace cutefish::ui;

void addCalculatorColors(ColorMixer& mixer, const Theme& theme)
{
    const bool dark = theme.darkMode;
    mixer[CalculatorColor::WindowBackground] = dark ? Color::rgb(0x20242C) : Color::rgb(0xEAEEF2);

    const Color key = dark ? Color::rgb(0x424C5B) : Color::rgb(0xF7F7F7);
    mixer[CalculatorColor::Key] = key;
    mixer[CalculatorColor::KeyRim] = dark ? Color::rgb(0x536072) : Color::rgb(0xFCFCFC);
    mixer[CalculatorColor::KeyHovered] = dark ? key.lighter(1.12) : key.darker(1.03);
    mixer[CalculatorColor::KeyPressed] = dark ? key.lighter(1.3) : key.darker(1.08);

    const Color operatorKey = dark ? Color::rgb(0x2D3440) : Color::rgb(0xEBEBEB);
    mixer[CalculatorColor::OperatorKey] = operatorKey;
    mixer[CalculatorColor::OperatorKeyRim] = dark ? Color::rgb(0x424D5B) : Color::rgb(0xF5F5F5);
    mixer[CalculatorColor::OperatorKeyHovered] = dark ? Color::rgb(0x394451) : operatorKey.darker(1.03);
    mixer[CalculatorColor::OperatorKeyPressed] = dark ? Color::rgb(0x52657A) : operatorKey.darker(1.08);

    mixer[CalculatorColor::AccentKey] = ColorId::Highlight;
    mixer[CalculatorColor::AccentKeyRim] = lighter(ColorId::Highlight, 1.2);
    mixer[CalculatorColor::AccentKeyHovered] = dark ? lighter(ColorId::Highlight, 1.06) : darker(ColorId::Highlight, 1.05);
    mixer[CalculatorColor::AccentKeyPressed] = dark ? lighter(ColorId::Highlight, 1.14) : darker(ColorId::Highlight, 1.14);

    mixer[CalculatorColor::InactiveAccentKey] = dark ? Color::rgb(0x6E6E6E) : Color::rgb(0xB8B8B8);
    mixer[CalculatorColor::InactiveAccentKeyRim] = dark ? Color::rgb(0x8A8A8A) : Color::rgb(0xCDCDCD);

    mixer[CalculatorColor::KeyShadow] = dark ? Color::rgb(0x000000).withAlpha(0) : Color::rgb(0x000000).withAlpha(0.07);
    mixer[CalculatorColor::HistoryBackground] = dark ? Color::rgb(0x282D36) : Color::rgb(0xF0F3F7);
    mixer[CalculatorColor::HistoryDivider] = dark ? Color::rgb(0x39414D) : Color::rgb(0xD5DEE8);
    mixer[CalculatorColor::HistorySelected] = dark ? Color::rgb(0x363F4D) : Color::rgb(0xE4EBF4);
    mixer[CalculatorColor::HistoryDelete] = dark ? Color::rgb(0xB54253) : Color::rgb(0xC03950);
    mixer[CalculatorColor::ErrorText] = dark ? Color::rgb(0xF3A1A7) : Color::rgb(0x9C2B40);
    mixer[CalculatorColor::SecondaryText] = dark ? Color::rgb(0xB5C1D0) : Color::rgb(0x4E5B6C);
}

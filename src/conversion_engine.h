// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once
#include <optional>
#include <span>
#include <string_view>

class ConversionEngine
{
public:
    enum class Category { Length, Area, Volume, Mass, Temperature, Time, Speed, Acceleration, Angle, Energy, Power, Pressure, Force, Frequency, DigitalStorage, DataRate, FuelConsumption };
    struct Unit { std::string_view name; long double scale; long double offset = 0; bool reciprocal = false; };
    static std::span<const Unit> units(Category category);
    static std::optional<long double> convert(Category category, long double value, std::string_view from, std::string_view to);
};

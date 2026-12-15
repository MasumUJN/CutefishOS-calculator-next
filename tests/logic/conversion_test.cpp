// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "conversion_engine.h"
#include <gtest/gtest.h>

static void near(long double value, long double expected)
{
    EXPECT_NEAR(value, expected, 1e-9L);
}

TEST(ConversionTest, TemperatureLengthAndBidirectional)
{
    auto c = ConversionEngine::convert(ConversionEngine::Category::Temperature, 0, "°C", "°F");
    ASSERT_TRUE(c); near(*c, 32);
    auto back = ConversionEngine::convert(ConversionEngine::Category::Temperature, *c, "°F", "°C");
    ASSERT_TRUE(back); near(*back, 0);
    auto miles = ConversionEngine::convert(ConversionEngine::Category::Length, 1, "mi", "km");
    ASSERT_TRUE(miles); near(*miles, 1.609344L);
}

TEST(ConversionTest, DecimalBinaryAndReciprocalUnits)
{
    auto kib = ConversionEngine::convert(ConversionEngine::Category::DigitalStorage, 1, "KiB", "byte");
    ASSERT_TRUE(kib); near(*kib, 1024);
    auto kb = ConversionEngine::convert(ConversionEngine::Category::DigitalStorage, 1, "kB", "byte");
    ASSERT_TRUE(kb); near(*kb, 1000);
    auto mpg = ConversionEngine::convert(ConversionEngine::Category::FuelConsumption, 25, "US mpg", "L/100 km");
    ASSERT_TRUE(mpg); near(*mpg, 9.4085833428554082L);
}

TEST(ConversionTest, UnknownUnitsAndZeroReciprocalAreErrors)
{
    EXPECT_FALSE(ConversionEngine::convert(ConversionEngine::Category::Length, 1, "parsec", "m"));
    EXPECT_FALSE(ConversionEngine::convert(ConversionEngine::Category::FuelConsumption, 0, "L/100 km", "km/L"));
}


TEST(ConversionTest, ConvertsAndRoundTripsEveryCategory)
{
    using C = ConversionEngine::Category;
    struct Sample {
        C category;
        const char* from;
        const char* to;
        long double expected;
    };
    const Sample samples[] = {
        {C::Length, "km", "m", 1000},
        {C::Area, "ha", "m²", 10000},
        {C::Volume, "L", "mL", 1000},
        {C::Mass, "kg", "g", 1000},
        {C::Temperature, "°C", "K", 274.15L},
        {C::Time, "h", "min", 60},
        {C::Speed, "m/s", "km/h", 3.6L},
        {C::Acceleration, "g₀", "m/s²", 9.80665L},
        {C::Angle, "turn", "°", 360},
        {C::Energy, "Wh", "J", 3600},
        {C::Power, "kW", "W", 1000},
        {C::Pressure, "bar", "kPa", 100},
        {C::Force, "kN", "N", 1000},
        {C::Frequency, "rpm", "Hz", 1.0L / 60},
        {C::DigitalStorage, "byte", "bit", 8},
        {C::DataRate, "byte/s", "bit/s", 8},
        {C::FuelConsumption, "km/L", "L/100 km", 100},
    };
    for (const auto& sample : samples) {
        const auto value = ConversionEngine::convert(sample.category, 1, sample.from, sample.to);
        ASSERT_TRUE(value) << sample.from;
        EXPECT_NEAR(*value, sample.expected, 1e-9L);
        const auto inverse = ConversionEngine::convert(sample.category, *value, sample.to, sample.from);
        ASSERT_TRUE(inverse) << sample.to;
        EXPECT_NEAR(*inverse, 1, 1e-9L);
    }
}

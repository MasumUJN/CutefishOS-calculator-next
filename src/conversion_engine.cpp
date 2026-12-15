// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "conversion_engine.h"
#include <cmath>

namespace {
using C = ConversionEngine::Category;
using U = ConversionEngine::Unit;
constexpr long double pi = 3.141592653589793238462643383279502884L;
#define UNITS(name, ...) constexpr U name[]{__VA_ARGS__}
UNITS(length, {"m",1}, {"km",1000}, {"cm",.01L}, {"mm",.001L}, {"mi",1609.344L}, {"yd",.9144L}, {"ft",.3048L}, {"in",.0254L}, {"nmi",1852});
UNITS(area, {"m²",1}, {"km²",1e6L}, {"cm²",1e-4L}, {"ha",1e4L}, {"acre",4046.8564224L}, {"ft²",.09290304L});
UNITS(volume, {"m³",1}, {"L",.001L}, {"mL",1e-6L}, {"US gal",.003785411784L}, {"US cup",.0002365882365L}, {"ft³",.028316846592L});
UNITS(mass, {"kg",1}, {"g",.001L}, {"mg",1e-6L}, {"lb",.45359237L}, {"oz",.028349523125L}, {"tonne",1000});
UNITS(temperature, {"K",1,0}, {"°C",1,273.15L}, {"°F",5.0L/9,273.15L-32*5.0L/9});
UNITS(time, {"s",1}, {"min",60}, {"h",3600}, {"day",86400}, {"week",604800}, {"year",31557600});
UNITS(speed, {"m/s",1}, {"km/h",1.0L/3.6L}, {"mph",.44704L}, {"kn",.5144444444444444L});
UNITS(acceleration, {"m/s²",1}, {"g₀",9.80665L});
UNITS(angle, {"rad",1}, {"°",pi/180}, {"turn",2*pi});
UNITS(energy, {"J",1}, {"kJ",1000}, {"cal",4.184L}, {"kcal",4184}, {"Wh",3600}, {"kWh",3.6e6L}, {"eV",1.602176634e-19L});
UNITS(power, {"W",1}, {"kW",1000}, {"MW",1e6L}, {"hp",745.6998715822702L});
UNITS(pressure, {"Pa",1}, {"kPa",1000}, {"bar",100000}, {"atm",101325}, {"psi",6894.757293168L});
UNITS(force, {"N",1}, {"kN",1000}, {"lbf",4.4482216152605L});
UNITS(frequency, {"Hz",1}, {"kHz",1e3L}, {"MHz",1e6L}, {"GHz",1e9L}, {"rpm",1.0L/60});
UNITS(storage, {"bit",1}, {"byte",8}, {"kB",8000}, {"MB",8e6L}, {"GB",8e9L}, {"TB",8e12L}, {"KiB",8192}, {"MiB",8388608}, {"GiB",8589934592.0L}, {"TiB",8796093022208.0L});
UNITS(rate, {"bit/s",1}, {"kbit/s",1000}, {"Mbit/s",1e6L}, {"Gbit/s",1e9L}, {"byte/s",8}, {"kB/s",8000}, {"MB/s",8e6L});
UNITS(fuel, {"km/L",1,0,false}, {"L/100 km",1,0,true}, {"US mpg",.425143707L,0,false}, {"UK mpg",.35400619L,0,false});
#undef UNITS
}

std::span<const ConversionEngine::Unit> ConversionEngine::units(Category c)
{
    switch (c) {
    case C::Length:return length; case C::Area:return area; case C::Volume:return volume; case C::Mass:return mass;
    case C::Temperature:return temperature; case C::Time:return time; case C::Speed:return speed; case C::Acceleration:return acceleration;
    case C::Angle:return angle; case C::Energy:return energy; case C::Power:return power; case C::Pressure:return pressure;
    case C::Force:return force; case C::Frequency:return frequency; case C::DigitalStorage:return storage; case C::DataRate:return rate;
    case C::FuelConsumption:return fuel;
    }
    return length;
}

std::optional<long double> ConversionEngine::convert(Category category, long double value, std::string_view from, std::string_view to)
{
    const auto list = units(category);
    const auto find = [&](std::string_view name) -> const Unit* { for (const auto& u : list) if (u.name == name) return &u; return nullptr; };
    const Unit* a = find(from); const Unit* b = find(to);
    if (!a || !b || !std::isfinite(value)) return {};
    long double base;
    if (a->reciprocal) { if (value == 0) return {}; base = 100 / value; }
    else base = value * a->scale + a->offset;
    if (b->reciprocal && base == 0) return {};
    long double result = b->reciprocal ? 100 / base : (base - b->offset) / b->scale;
    if (!std::isfinite(result)) return {};
    return result;
}

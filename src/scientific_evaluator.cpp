// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "scientific_evaluator.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {
constexpr long double Pi = 3.141592653589793238462643383279502884L;

struct Parser {
    std::string_view text;
    size_t at = 0;
    long double answer;
    bool degrees;
    size_t error = 0;

    void spaces() { while (at < text.size() && (text[at] == ' ' || text[at] == '\t')) ++at; }
    bool eat(char c) { spaces(); if (at < text.size() && text[at] == c) { ++at; return true; } return false; }
    bool fail() { error = at; return false; }
    struct Operand
    {
        long double value;
        bool percent = false;
    };

    std::optional<long double> expression()
    {
        const auto first = term();
        if (!first)
            return {};
        long double value = first->value;
        for (;;) {
            const bool plus = eat('+');
            if (!plus && !eat('-'))
                return checked(value);
            const auto next = term();
            if (!next)
                return {};
            const long double amount = next->percent ? value * next->value : next->value;
            value += plus ? amount : -amount;
        }
    }

    std::optional<Operand> term()
    {
        auto x = unary();
        if (!x)
            return {};
        for (;;) {
            const bool multiply = eat('*');
            if (!multiply && !eat('/'))
                return x;
            const auto y = unary();
            if (!y)
                return {};
            if (!multiply && y->value == 0)
                return fail(), std::nullopt;
            const auto value = checked(multiply ? x->value * y->value : x->value / y->value);
            if (!value)
                return {};
            x = Operand{*value};
        }
    }

    std::optional<Operand> unary()
    {
        if (eat('+'))
            return unary();
        if (eat('-')) {
            auto x = unary();
            if (x)
                x->value = -x->value;
            return x;
        }
        return power();
    }

    std::optional<Operand> power()
    {
        const auto x = postfix();
        if (!x || !eat('^'))
            return x;
        const auto y = unary();
        if (!y)
            return {};
        const auto value = checked(std::pow(x->value, y->value));
        if (!value)
            return {};
        return Operand{*value};
    }

    std::optional<Operand> postfix()
    {
        const auto x = primary();
        if (!x)
            return {};
        Operand result{*x};
        for (;;) {
            if (eat('%')) {
                result = {result.value / 100, true};
            } else if (eat('!')) {
                const auto value = result.value;
                if (value < 0 || std::floor(value) != value || value > 170)
                    return fail(), std::nullopt;
                long double factorial = 1;
                for (unsigned i = 2; i <= static_cast<unsigned>(value); ++i)
                    factorial *= i;
                result = {factorial};
            } else {
                return result;
            }
        }
    }
    std::optional<long double> primary()
    {
        spaces();
        if (eat('(')) { auto x = expression(); if (!x || !eat(')')) return fail(), std::nullopt; return x; }
        if (at >= text.size()) return fail(), std::nullopt;
        if ((text[at] >= '0' && text[at] <= '9') || text[at] == '.') {
            long double value = 0;
            const char* begin = text.data() + at;
            const char* end = text.data() + text.size();
            auto [next, ec] = std::from_chars(begin, end, value, std::chars_format::general);
            if (ec != std::errc{} || next == begin) return fail(), std::nullopt;
            at = static_cast<size_t>(next - text.data());
            return checked(value);
        }
        if (text[at] >= 'a' && text[at] <= 'z') {
            const size_t start = at++;
            while (at < text.size() && ((text[at] >= 'a' && text[at] <= 'z') || (text[at] >= '0' && text[at] <= '9'))) ++at;
            const std::string name(text.substr(start, at - start));
            if (name == "pi") return Pi;
            if (name == "e") return std::exp(1.0L);
            if (name == "ans") return answer;
            if (!eat('(')) return fail(), std::nullopt;
            const bool emptyCall = eat(')');
            std::optional<long double> x;
            std::optional<long double> y;
            if (!emptyCall) {
                x = expression(); if (!x) return {};
                if (eat(',')) { y = expression(); if (!y) return {}; }
                if (!eat(')')) return fail(), std::nullopt;
            }
            const long double angle = x && degrees ? *x * Pi / 180 : x.value_or(0);
            long double value = 0;
            if (name == "rand" && emptyCall) value = ScientificEvaluator::random();
            else if (x && name == "sqrt" && !y && *x >= 0) value = std::sqrt(*x);
            else if (x && name == "cbrt" && !y) value = std::cbrt(*x);
            else if (x && name == "root" && y && *x != 0) value = (*y < 0 && std::fmod(std::abs(*x), 2) == 1) ? -std::pow(-*y, 1 / *x) : std::pow(*y, 1 / *x);
            else if (x && name == "ln" && !y && *x > 0) value = std::log(*x);
            else if (x && name == "log" && !y && *x > 0) value = std::log10(*x);
            else if (x && name == "log2" && !y && *x > 0) value = std::log2(*x);
            else if (x && name == "log" && y && *x > 0 && *x != 1 && *y > 0) value = std::log(*y) / std::log(*x);
            else if (x && name == "sin" && !y) value = std::sin(angle);
            else if (x && name == "cos" && !y) value = std::cos(angle);
            else if (x && name == "tan" && !y) {
                // Odd quarter-turns are undefined. Keep nearby valid angles.
                const long double halfTurn = degrees ? 180 : Pi;
                if (std::abs(std::remainder(*x, halfTurn)) == halfTurn / 2)
                    return fail(), std::nullopt;
                value = std::tan(angle);
            }
            else if (x && name == "asin" && !y && std::abs(*x) <= 1) value = std::asin(*x) * (degrees ? 180 / Pi : 1);
            else if (x && name == "acos" && !y && std::abs(*x) <= 1) value = std::acos(*x) * (degrees ? 180 / Pi : 1);
            else if (x && name == "atan" && !y) value = std::atan(*x) * (degrees ? 180 / Pi : 1);
            else if (x && name == "sinh" && !y) value = std::sinh(*x);
            else if (x && name == "cosh" && !y) value = std::cosh(*x);
            else if (x && name == "tanh" && !y) value = std::tanh(*x);
            else if (x && name == "asinh" && !y) value = std::asinh(*x);
            else if (x && name == "acosh" && !y && *x >= 1) value = std::acosh(*x);
            else if (x && name == "atanh" && !y && std::abs(*x) < 1) value = std::atanh(*x);
            else if (x && name == "exp" && !y) value = std::exp(*x);
            else if (x && name == "pow" && y) value = std::pow(*x, *y);
            else if (x && name == "powr" && y) value = std::pow(*y, *x);
            else if (x && name == "abs" && !y) value = std::abs(*x);
            else return fail(), std::nullopt;
            return checked(value);
        }
        // π is accepted as a native keypad constant.
        if (text.substr(at).starts_with("π")) { at += 2; return Pi; }
        return fail(), std::nullopt;
    }
    std::optional<long double> checked(long double x)
    {
        if (!std::isfinite(x)) return fail(), std::nullopt;
        return x;
    }
};
}

long double ScientificEvaluator::random()
{
    static thread_local std::mt19937_64 generator(std::random_device{}());
    constexpr uint64_t denominator = 1'000'000'000'000'000;
    std::uniform_int_distribution<uint64_t> samples(0, denominator - 1);
    return static_cast<long double>(samples(generator)) / denominator;
}

ScientificEvaluator::Result ScientificEvaluator::evaluate(std::string_view expression, bool degrees)
{
    if (expression.size() > MaximumExpressionBytes) return {{}, MaximumExpressionBytes};
    std::string normalized;
    normalized.reserve(expression.size());
    std::vector<size_t> sourceOffsets;
    sourceOffsets.reserve(expression.size() + 1);
    constexpr std::pair<std::string_view, char> operators[] = {{"×", '*'}, {"÷", '/'}, {"−", '-'}};
    for (size_t i = 0; i < expression.size();) {
        sourceOffsets.push_back(i);
        const auto remaining = expression.substr(i);
        const auto* match = std::find_if(std::begin(operators), std::end(operators), [&](const auto& entry) {
            return remaining.starts_with(entry.first);
        });
        if (match != std::end(operators)) {
            normalized.push_back(match->second);
            i += match->first.size();
        } else {
            normalized.push_back(expression[i++]);
        }
    }
    sourceOffsets.push_back(expression.size());
    Parser parser{normalized, 0, m_answer, degrees};
    auto value = parser.expression();
    parser.spaces();
    if (!value || parser.at != normalized.size())
        return {{}, sourceOffsets[value ? parser.at : parser.error]};
    m_answer = *value;
    return {value, 0};
}

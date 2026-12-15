// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <optional>
#include <string_view>

// Scientific expression engine. Basic calculator arithmetic continues to use
// Decimal; this evaluator uses long double for transcendental functions.
class ScientificEvaluator
{
public:
    struct Result {
        std::optional<long double> value;
        size_t errorPosition = 0;
    };

    static constexpr size_t MaximumExpressionBytes = 4096;

    Result evaluate(std::string_view expression, bool degrees = true);
    // A fraction in [0, 1), with at most 15 decimal places.
    static long double random();
    void memoryClear() { m_memory = 0; m_hasMemory = false; }
    void memoryAdd(long double value) { m_memory += value; m_hasMemory = true; }
    void memorySubtract(long double value) { m_memory -= value; m_hasMemory = true; }
    std::optional<long double> memoryRecall() const { return m_hasMemory ? std::optional(m_memory) : std::nullopt; }

private:
    long double m_answer = 0;
    long double m_memory = 0;
    bool m_hasMemory = false;
};

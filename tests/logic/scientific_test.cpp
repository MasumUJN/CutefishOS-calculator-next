// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "scientific_evaluator.h"
#include <gtest/gtest.h>
#include <cmath>

static void near(ScientificEvaluator& evaluator, const char* expression, long double expected, bool degrees = true)
{
    const auto result = evaluator.evaluate(expression, degrees);
    ASSERT_TRUE(result.value) << expression << " at " << result.errorPosition;
    EXPECT_NEAR(*result.value, expected, 1e-12L) << expression;
}

TEST(ScientificTest, PrecedencePowersAndParentheses)
{
    ScientificEvaluator e;
    near(e, "2+3*4", 14);
    near(e, "(2+3)*4", 20);
    near(e, "2^3^2", 512);
    near(e, "-2^2", -4);
    near(e, "2×3−4÷2", 4);
    const auto incomplete = e.evaluate("1×");
    EXPECT_FALSE(incomplete.value);
    EXPECT_EQ(incomplete.errorPosition, std::string_view("1×").size());
}

TEST(ScientificTest, TrigonometryAndConstants)
{
    ScientificEvaluator e;
    near(e, "sin(30)", 0.5L);
    near(e, "sin(pi/2)", 1, false);
    near(e, "sin(π/2)", 1, false);
    near(e, "cos(0)", 1);
    near(e, "asin(0.5)", 30);
    EXPECT_FALSE(e.evaluate("tan(90)").value);
    EXPECT_FALSE(e.evaluate("tan(pi/2)", false).value);
}

TEST(ScientificTest, RootsLogsAndFactorial)
{
    ScientificEvaluator e;
    near(e, "sqrt(144)", 12);
    near(e, "log(1000)", 3);
    near(e, "log2(1024)", 10);
    near(e, "log(2,8)", 3);
    near(e, "log(2,1)", 0);
    EXPECT_FALSE(e.evaluate("log(1,2)").value);
    near(e, "5!", 120);
    EXPECT_FALSE(e.evaluate("ln(0)").value);
    EXPECT_FALSE(e.evaluate("sqrt(-1)").value);
    EXPECT_FALSE(e.evaluate("(-1)! ").value);
}

TEST(ScientificTest, MemoryAndAnswer)
{
    ScientificEvaluator e;
    near(e, "2+3", 5);
    e.memoryAdd(5);
    e.memorySubtract(2);
    ASSERT_TRUE(e.memoryRecall());
    EXPECT_EQ(*e.memoryRecall(), 3);
    near(e, "ans*2", 10);
    e.memoryClear();
    EXPECT_FALSE(e.memoryRecall());
}


TEST(ScientificTest, PercentBindsToTheOperandAndMatchesBasicAddition)
{
    ScientificEvaluator e;
    near(e, "50%", 0.5L);
    near(e, "100÷50%", 200);
    near(e, "200×10%", 20);
    near(e, "200+10%", 220);
    near(e, "200−10%", 180);
    near(e, "100+50+10%", 165);
    near(e, "100+-10%", 90);
}

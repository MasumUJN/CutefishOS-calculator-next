// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "programmer_engine.h"
#include <gtest/gtest.h>

TEST(ProgrammerTest, BasesAndMasking)
{
    ProgrammerEngine p(ProgrammerEngine::Width::Bits8);
    ASSERT_TRUE(p.parse("FF", ProgrammerEngine::Base::Hexadecimal));
    EXPECT_EQ(p.value(), 255u);
    EXPECT_EQ(p.format(ProgrammerEngine::Base::Decimal), "255");
    EXPECT_EQ(p.signedValue(), -1);
    p.setWidth(ProgrammerEngine::Width::Bits16);
    EXPECT_EQ(p.value(), 255u);
    p.setWidth(ProgrammerEngine::Width::Bits8);
    p.setValue(0x1ff);
    EXPECT_EQ(p.format(ProgrammerEngine::Base::Hexadecimal), "FF");
    ASSERT_TRUE(p.parse("10000", ProgrammerEngine::Base::Hexadecimal));
    EXPECT_EQ(p.value(), 0u); // 16-bit input wraps at the selected word size.
    EXPECT_TRUE(p.validDigit('F', ProgrammerEngine::Base::Hexadecimal));
    EXPECT_FALSE(p.validDigit('2', ProgrammerEngine::Base::Binary));
}

TEST(ProgrammerTest, LogicAndSignedBoundaries)
{
    ProgrammerEngine p(ProgrammerEngine::Width::Bits8);
    p.setValue(0b1010); p.apply(ProgrammerEngine::Operation::And, 0b1100);
    EXPECT_EQ(p.value(), 0b1000u);
    p.setValue(0x7f); p.apply(ProgrammerEngine::Operation::Not);
    EXPECT_EQ(p.value(), 0x80u);
    EXPECT_EQ(p.signedValue(), -128);
    EXPECT_FALSE(p.apply(ProgrammerEngine::Operation::Modulo, 0));
}

TEST(ProgrammerTest, ShiftsRotationsAndReversals)
{
    ProgrammerEngine p(ProgrammerEngine::Width::Bits8);
    p.setValue(0x81);
    p.apply(ProgrammerEngine::Operation::RotateLeft, 1);
    EXPECT_EQ(p.value(), 0x03u);
    p.setValue(0x81);
    p.apply(ProgrammerEngine::Operation::ArithmeticRight, 1);
    EXPECT_EQ(p.value(), 0xc0u);
    p.apply(ProgrammerEngine::Operation::ShiftLeft, 8);
    EXPECT_EQ(p.value(), 0u);
    p.setWidth(ProgrammerEngine::Width::Bits16);
    p.setValue(0x1234);
    p.apply(ProgrammerEngine::Operation::ReverseBytes);
    EXPECT_EQ(p.value(), 0x3412u);
    EXPECT_TRUE(ProgrammerEngine::isUnicodeScalar(0x1f642));
    EXPECT_FALSE(ProgrammerEngine::isUnicodeScalar(0xd800));
}


TEST(ProgrammerTest, EveryOperationAndLargeShiftCounts)
{
    using Op = ProgrammerEngine::Operation;
    ProgrammerEngine engine(ProgrammerEngine::Width::Bits8);
    struct Sample {
        Op op;
        uint64_t right;
        uint64_t expected;
    };
    const Sample samples[] = {
        {Op::And, 0x3c, 0x24}, {Op::Or, 0x3c, 0xbd}, {Op::Xor, 0x3c, 0x99},
        {Op::Not, 0, 0x5a}, {Op::Nand, 0x3c, 0xdb}, {Op::Nor, 0x3c, 0x42}, {Op::Xnor, 0x3c, 0x66},
        {Op::ShiftLeft, 1, 0x4a}, {Op::ShiftRight, 1, 0x52}, {Op::ArithmeticRight, 1, 0xd2},
        {Op::RotateLeft, 1, 0x4b}, {Op::RotateRight, 1, 0xd2},
        {Op::ReverseBytes, 0, 0xa5}, {Op::ReverseBits, 0, 0xa5}, {Op::Modulo, 7, 4},
        {Op::ShiftLeft, uint64_t(1) << 32, 0}, {Op::ShiftRight, uint64_t(1) << 32, 0},
        {Op::ArithmeticRight, uint64_t(1) << 32, 0xff},
    };
    for (const auto& sample : samples) {
        engine.setValue(0xa5);
        ASSERT_TRUE(engine.apply(sample.op, sample.right));
        EXPECT_EQ(engine.value(), sample.expected) << static_cast<int>(sample.op);
    }
}

TEST(ProgrammerTest, GroupedValuesRoundTripInEveryBase)
{
    using Base = ProgrammerEngine::Base;
    ProgrammerEngine engine(ProgrammerEngine::Width::Bits64);
    for (auto base : {Base::Binary, Base::Octal, Base::Decimal, Base::Hexadecimal}) {
        engine.setValue(0x1234abcd);
        const auto grouped = engine.format(base, true);
        engine.setValue(0);
        ASSERT_TRUE(engine.parse(grouped, base)) << grouped;
        EXPECT_EQ(engine.value(), 0x1234abcdu);
    }
}

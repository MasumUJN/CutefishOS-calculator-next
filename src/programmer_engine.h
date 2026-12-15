// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Fixed-width unsigned bit-pattern model. Arithmetic bitwise operations wrap
// to the selected word width; signed interpretation is two's-complement.
class ProgrammerEngine
{
public:
    enum class Width : unsigned { Bits8 = 8, Bits16 = 16, Bits32 = 32, Bits64 = 64 };
    enum class Base : unsigned { Binary = 2, Octal = 8, Decimal = 10, Hexadecimal = 16 };
    enum class Operation {
        And, Or, Xor, Not, Nand, Nor, Xnor, ShiftLeft, ShiftRight, ArithmeticRight,
        RotateLeft, RotateRight, ReverseBytes, ReverseBits, Modulo, Add, Subtract,
        Multiply, Divide, Negate, ReverseWords
    };
    enum class TokenKind { Number, Open, Close, Infix, Postfix };
    struct Token {
        TokenKind kind;
        uint64_t value = 0;
        Operation op = Operation::Add;
    };
    enum class Error { None, Incomplete, DivideByZero };
    struct Evaluation {
        uint64_t value = 0;
        Error error = Error::Incomplete;
        std::optional<Token> repeat;
    };
    static Evaluation evaluate(std::span<const Token> tokens, Width width);

    explicit ProgrammerEngine(Width width = Width::Bits64) : m_width(width) {}
    Width width() const { return m_width; }
    uint64_t value() const { return m_value & mask(); }
    void setWidth(Width width) { m_width = width; m_value &= mask(); }
    void setValue(uint64_t value) { m_value = value & mask(); }
    bool parse(std::string_view text, Base base);
    std::string format(Base base, bool group = false) const;
    int64_t signedValue() const;
    bool apply(Operation operation, uint64_t right = 0);
    bool validDigit(char digit, Base base) const;
    static bool isUnicodeScalar(uint32_t codepoint);

private:
    uint64_t mask() const { return m_width == Width::Bits64 ? UINT64_MAX : (uint64_t(1) << static_cast<unsigned>(m_width)) - 1; }
    unsigned bits() const { return static_cast<unsigned>(m_width); }
    Width m_width;
    uint64_t m_value = 0;
};

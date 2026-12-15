// SPDX-FileCopyrightText: 2026 The Cutefish Calculator Next contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "programmer_engine.h"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cctype>

bool ProgrammerEngine::parse(std::string_view text, Base base)
{
    std::string digits;
    if (text.find(' ') != std::string_view::npos) {
        digits = text;
        std::erase(digits, ' ');
        text = digits;
    }
    if (text.empty()) return false;
    uint64_t parsed = 0;
    const unsigned radix = static_cast<unsigned>(base);
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed, static_cast<int>(radix));
    if (error != std::errc{} || end != text.data() + text.size()) return false;
    setValue(parsed);
    return true;
}

std::string ProgrammerEngine::format(Base base, bool group) const
{
    char buffer[70]{};
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value(), static_cast<int>(base));
    if (error != std::errc{}) return {};
    std::string result(buffer, end);
    if (base == Base::Hexadecimal)
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if (group) {
        const size_t groupSize = base == Base::Binary ? 4 : base == Base::Hexadecimal ? 2 : 3;
        for (size_t i = result.size(); i > groupSize; i -= groupSize)
            result.insert(i - groupSize, " ");
    }
    return result;
}

int64_t ProgrammerEngine::signedValue() const
{
    uint64_t extended = value();
    const uint64_t sign = uint64_t(1) << (bits() - 1);
    if (extended & sign) extended |= ~mask();
    return std::bit_cast<int64_t>(extended);
}

bool ProgrammerEngine::apply(Operation operation, uint64_t right)
{
    const uint64_t m = mask();
    const uint64_t a = value(), b = right & m;
    const uint64_t n = right;
    switch (operation) {
    case Operation::And: m_value = a & b; break;
    case Operation::Or: m_value = a | b; break;
    case Operation::Xor: m_value = a ^ b; break;
    case Operation::Not: m_value = ~a; break;
    case Operation::Nand: m_value = ~(a & b); break;
    case Operation::Nor: m_value = ~(a | b); break;
    case Operation::Xnor: m_value = ~(a ^ b); break;
    case Operation::ShiftLeft: m_value = n >= bits() ? 0 : a << n; break;
    case Operation::ShiftRight: m_value = n >= bits() ? 0 : a >> n; break;
    case Operation::ArithmeticRight: {
        if (n >= bits()) m_value = (a & (uint64_t(1) << (bits() - 1))) ? m : 0;
        else if (n == 0) m_value = a;
        else m_value = (a >> n) | ((a & (uint64_t(1) << (bits() - 1))) ? (m << (bits() - n)) & m : 0);
        break;
    }
    case Operation::RotateLeft: { const unsigned r = n % bits(); m_value = r ? (a << r) | (a >> (bits() - r)) : a; break; }
    case Operation::RotateRight: { const unsigned r = n % bits(); m_value = r ? (a >> r) | (a << (bits() - r)) : a; break; }
    case Operation::ReverseBytes: {
        uint64_t out = 0; for (unsigned i = 0; i < bits() / 8; ++i) out |= ((a >> (8 * i)) & 0xff) << (bits() - 8 * (i + 1)); m_value = out; break;
    }
    case Operation::ReverseBits: {
        uint64_t out = 0; for (unsigned i = 0; i < bits(); ++i) out |= ((a >> i) & 1) << (bits() - i - 1); m_value = out; break;
    }
    case Operation::Modulo: if (!b) return false; m_value = a % b; break;
    case Operation::Add: m_value = a + b; break;
    case Operation::Subtract: m_value = a - b; break;
    case Operation::Multiply: m_value = a * b; break;
    case Operation::Divide: if (!b) return false; m_value = a / b; break;
    case Operation::Negate: m_value = uint64_t{0} - a; break;
    case Operation::ReverseWords: {
        uint64_t out = 0;
        for (unsigned i = 0; i < bits() / 16; ++i)
            out |= ((a >> (16 * i)) & 0xffff) << (bits() - 16 * (i + 1));
        m_value = bits() < 16 ? a : out;
        break;
    }
    }
    m_value &= m;
    return true;
}

bool ProgrammerEngine::validDigit(char digit, Base base) const
{
    const unsigned char c = static_cast<unsigned char>(digit);
    const int upper = std::toupper(c);
    const int value = c >= '0' && c <= '9' ? c - '0' : upper >= 'A' && upper <= 'F' ? upper - 'A' + 10 : 99;
    return value < static_cast<int>(base);
}

bool ProgrammerEngine::isUnicodeScalar(uint32_t codepoint)
{
    return codepoint <= 0x10ffff && !(codepoint >= 0xd800 && codepoint <= 0xdfff);
}

namespace {
using Engine = ProgrammerEngine;
using Op = Engine::Operation;
using Kind = Engine::TokenKind;

int precedence(Op op)
{
    switch (op) {
    case Op::Or: case Op::Nor: return 1;
    case Op::Xor: case Op::Xnor: return 2;
    case Op::And: case Op::Nand: return 3;
    case Op::ShiftLeft: case Op::ShiftRight: case Op::ArithmeticRight: return 4;
    case Op::Add: case Op::Subtract: return 5;
    case Op::Multiply: case Op::Divide: case Op::Modulo: return 6;
    default: return 0;
    }
}

class ExpressionParser
{
public:
    ExpressionParser(std::span<const Engine::Token> tokens, Engine::Width width)
        : m_tokens(tokens), m_engine(width) {}

    Engine::Evaluation evaluate()
    {
        const auto result = expression(1);
        return result.error != Engine::Error::None || m_pos == m_tokens.size() ? result : Engine::Evaluation{};
    }

private:
    bool next(Kind kind) const { return m_pos < m_tokens.size() && m_tokens[m_pos].kind == kind; }

    Engine::Evaluation primary()
    {
        Engine::Evaluation result;
        if (next(Kind::Open)) {
            ++m_pos;
            result = expression(1);
            if (result.error != Engine::Error::None)
                return result;
            if (!next(Kind::Close))
                return {};
            ++m_pos;
        } else if (next(Kind::Number)) {
            m_engine.setValue(m_tokens[m_pos++].value);
            result = {m_engine.value(), Engine::Error::None, {}};
        } else {
            return {};
        }
        while (next(Kind::Postfix)) {
            const auto token = m_tokens[m_pos++];
            m_engine.setValue(result.value);
            if (!m_engine.apply(token.op, token.value))
                return {0, Engine::Error::DivideByZero, {}};
            result = {m_engine.value(), Engine::Error::None, {}};
        }
        return result;
    }

    Engine::Evaluation expression(int minimum)
    {
        auto left = primary();
        while (left.error == Engine::Error::None && next(Kind::Infix)) {
            const Op op = m_tokens[m_pos].op;
            const int strength = precedence(op);
            if (strength < minimum)
                break;
            ++m_pos;
            const auto right = expression(strength + 1);
            if (right.error != Engine::Error::None)
                return right;
            m_engine.setValue(left.value);
            if (!m_engine.apply(op, right.value))
                return {0, Engine::Error::DivideByZero, {}};
            left = {m_engine.value(), Engine::Error::None, Engine::Token{Kind::Infix, right.value, op}};
        }
        return left;
    }

    std::span<const Engine::Token> m_tokens;
    Engine m_engine;
    size_t m_pos = 0;
};
}

ProgrammerEngine::Evaluation ProgrammerEngine::evaluate(std::span<const Token> tokens, Width width)
{
    // Also bounds nesting depth on malformed input.
    return tokens.size() <= 256 ? ExpressionParser(tokens, width).evaluate() : Evaluation{};
}

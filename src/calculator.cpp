// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calculator.h"

#include <ctime>

static constexpr std::string_view kOperators[] = {"+", "−", "-", "×", "*", "÷", "/"};

static bool isContinuationByte(char c)
{
    return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

static bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

static bool isOperator(std::string_view key)
{
    for (const std::string_view op : kOperators) {
        if (key == op)
            return true;
    }
    return false;
}

static bool endsWithOperator(std::string_view text)
{
    for (const std::string_view op : kOperators) {
        if (text.ends_with(op))
            return true;
    }
    return false;
}

static bool expectsOperand(std::string_view prefix)
{
    return prefix.empty() || prefix.ends_with("(") || endsWithOperator(prefix);
}

static size_t finalBinaryOperator(std::string_view expression)
{
    size_t operation = std::string_view::npos;
    int depth = 0;
    for (size_t i = 0; i < expression.size();) {
        const auto suffix = expression.substr(i);
        if (suffix.starts_with("("))
            ++depth;
        else if (suffix.starts_with(")"))
            --depth;

        std::string_view matched;
        for (const auto op : kOperators) {
            if (suffix.starts_with(op)) {
                matched = op;
                break;
            }
        }
        if (depth == 0 && !matched.empty()) {
            const bool sign = matched == "+" || matched == "-" || matched == "−";
            if (!sign || !expectsOperand(expression.substr(0, i)))
                operation = i;
        }
        i += matched.empty() ? 1 : matched.size();
    }
    return operation;
}

// The number being typed at the end: its digits and point.
static std::string_view lastNumber(const std::string& text)
{
    size_t start = text.size();
    while (start > 0 && (isDigit(text[start - 1]) || text[start - 1] == '.'))
        --start;
    return std::string_view(text).substr(start);
}

void Calculator::press(std::string_view key)
{
    if (key != "=")
        m_operation.clear();
    if (key == Clear) {
        m_expression.clear();
        m_shownResult.clear();
        m_showingResult = false;
        m_repeat.clear();
        return;
    }
    if (key == Backspace) {
        m_expression = backspace(m_expression);
        if (!m_expression.starts_with(m_shownResult))
            m_shownResult.clear();
        m_showingResult = false;
        m_repeat.clear();
        return;
    }
    if (key == "=") {
        m_lastResult = {};
        if (m_showingResult && !m_repeat.empty()) {
            const std::string repeated = m_expression + m_repeat;
            if (const std::optional<std::string> result = calculate(repeated))
                m_expression = *result;
            return;
        }
        if (m_expression.empty() || endsWithOperator(m_expression))
            return;
        const size_t operation = finalBinaryOperator(m_expression);
        m_repeat.clear();
        if (operation != std::string::npos && operation + 1 < m_expression.size())
            m_repeat = m_expression.substr(operation);
        if (const std::optional<std::string> result = calculate(m_expression)) {
            m_expression = *result;
            m_showingResult = true;
        }
        return;
    }

    if (key == Sign) {
        m_repeat.clear();
        if (m_showingResult) {
            if (m_expression.starts_with("-"))
                m_expression.erase(0, 1);
            else if (m_expression.starts_with("−"))
                m_expression.erase(0, 3);
            else
                m_expression.insert(0, "−");
        } else if (!m_expression.empty()) {
            const std::string_view number = lastNumber(m_expression);
            const size_t start = m_expression.size() - number.size();
            if (number.empty()) return;
            const auto prefix = std::string_view(m_expression).substr(0, start);
            size_t unaryLength = 0;
            for (std::string_view sign : {"−", "-"}) {
                if (prefix.ends_with(sign) && expectsOperand(prefix.substr(0, prefix.size() - sign.size()))) {
                    unaryLength = sign.size();
                    break;
                }
            }
            if (unaryLength)
                m_expression.erase(start - unaryLength, unaryLength);
            else
                m_expression.insert(start, "−");
        }
        if (!m_expression.starts_with(m_shownResult))
            m_shownResult.clear();
        m_showingResult = false;
        return;
    }

    const bool numberKey = key == "." || key == "00" || (key.size() == 1 && isDigit(key[0]));
    if (numberKey && (m_showingResult || m_expression.empty())) {
        m_expression.clear();
        m_shownResult.clear();
    }
    m_showingResult = false;
    if (key != "=") m_repeat.clear();

    if (isOperator(key)) {
        if (m_expression.empty())
            m_expression = "0";
        else if (endsWithOperator(m_expression))
            m_expression = backspace(m_expression);
        else if (m_expression.back() == '.')
            m_expression.pop_back();
        m_expression += key;
        return;
    }
    if (key == "%") {
        if (m_expression.empty() || endsWithOperator(m_expression) || m_expression.back() == '%')
            return;
        if (m_expression.back() == '.')
            m_expression.pop_back();
        m_expression += key;
        return;
    }
    if (!numberKey || (!m_expression.empty() && m_expression.back() == '%'))
        return;

    const std::string_view number = lastNumber(m_expression);
    if (key == ".") {
        if (number.find('.') != std::string_view::npos)
            return;
        m_expression += number.empty() ? "0." : ".";
    } else if (key == "00") {
        if (number == "0")
            return;
        m_expression += number.empty() ? "0" : "00";
    } else if (number == "0") {
        m_expression.back() = key[0];
    } else {
        m_expression += key;
    }
}

std::optional<std::string> Calculator::calculate(const std::string& expression)
{
    // The shown result rounds its value; the full value is in ans. A digit
    // or a point after it would make it part of another number.
    std::string source = expression;
    if (!m_shownResult.empty() && expression.size() > m_shownResult.size() && expression.starts_with(m_shownResult)) {
        const char next = expression[m_shownResult.size()];
        if (!(next >= '0' && next <= '9') && next != '.')
            source = "ans" + expression.substr(m_shownResult.size());
    }

    m_lastResult = m_evaluator.evaluate(source);
    if (!m_lastResult.value)
        return std::nullopt;

    const std::string result = format(*m_lastResult.value);
    recordHistory(expression, result);
    if (expression != result)
        m_operation = expression;
    m_shownResult = result;
    return result;
}

void Calculator::clearHistory()
{
    m_history.clear();
}

void Calculator::removeHistoryEntry(size_t index)
{
    if (index < m_history.size())
        m_history.erase(m_history.begin() + index);
}

std::string Calculator::currentHistoryDay()
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    char date[16]{};
    if (localtime_r(&now, &local))
        std::strftime(date, sizeof(date), "%Y-%m-%d", &local);
    return date;
}

void Calculator::recordHistory(const std::string& expression, const std::string& result, bool scientific, bool degrees)
{
    if (!expression.empty() && expression != result)
        m_history.push_back({expression, result, currentHistoryDay(), scientific, degrees});
}

void Calculator::recallExpression(const std::string& expression)
{
    m_expression = expression;
    m_operation.clear();
    m_showingResult = false;
    m_shownResult.clear();
    m_repeat.clear();
}

std::string Calculator::format(const Decimal& value)
{
    return value.toFixed(DisplayDecimals);
}

std::string Calculator::backspace(const std::string& text)
{
    size_t end = text.size();
    if (end == 0)
        return text;
    --end;
    while (end > 0 && isContinuationByte(text[end]))
        --end;
    return text.substr(0, end);
}

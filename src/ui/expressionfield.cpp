// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "expressionfield.h"

#include "colors.h"

#include "base/i18n.h"
#include "base/locale.h"

#include "ui/label.h"
#include "ui/theme.h"

#include <algorithm>
#include <string_view>

using namespace cutefish::ui;
using cutefish::i18n::tr;

namespace {
using cutefish::base::Locale;

bool digit(char c) { return c >= '0' && c <= '9'; }
bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

std::string groupOperation(std::string_view operation)
{
    const Locale& system = Locale::system();
    // A minimal session may have only the C locale. Use standard decimal grouping there.
    static const Locale fallback("en_US");
    const Locale& locale = system.language() == "C" ? fallback : system;
    const std::string separator = locale.groupSeparator();
    const std::string decimal = locale.decimalPoint();

    // Ask the Toolkit for its grouping pattern, then apply it to the original digits.
    // Parsing through a fixed-width integer or a float would lose some valid operands.
    const std::string sample = locale.toString(int64_t{111111111111111111});
    const size_t last = separator.empty() ? std::string::npos : sample.rfind(separator);
    const size_t previous = last > 0 && last != std::string::npos ? sample.rfind(separator, last - 1)
                                                                 : std::string::npos;
    const size_t digitBytes = locale.toString(1).size();
    const size_t primary = last == std::string::npos ? 0 : (sample.size() - last - separator.size()) / digitBytes;
    const size_t secondary = previous == std::string::npos ? primary : (last - previous - separator.size()) / digitBytes;
    const size_t minimum = primary && locale.toString(1111).find(separator) == std::string::npos
        ? std::max(primary + 1, size_t{5}) : primary + 1;

    std::string result;
    result.reserve(operation.size());
    for (size_t pos = 0; pos < operation.size();) {
        const size_t start = pos;
        if (letter(operation[pos])) {
            ++pos;
            while (pos < operation.size() && (letter(operation[pos]) || digit(operation[pos])))
                ++pos;
            result += operation.substr(start, pos - start);
            continue;
        }
        if (!digit(operation[pos]) && operation[pos] != '.') {
            if (operation[pos] == ',')
                result += decimal == "," ? "; " : ", ";
            else
                result += operation[pos];
            ++pos;
            continue;
        }
        // Only the integer portion of a literal gets grouping. Keep all mantissa
        // digits and preserve the exponent text, including its sign and zeros.
        while (pos < operation.size() && digit(operation[pos]))
            ++pos;
        const auto integer = operation.substr(start, pos - start);
        if (primary && secondary && integer.size() >= minimum) {
            size_t group = (integer.size() - primary) % secondary;
            if (!group)
                group = secondary;
            size_t offset = 0;
            while (offset + primary < integer.size()) {
                result += integer.substr(offset, group);
                result += separator;
                offset += group;
                group = secondary;
            }
            result += integer.substr(offset);
        } else {
            result += integer;
        }
        if (pos < operation.size() && operation[pos] == '.') {
            result += decimal;
            const size_t fraction = ++pos;
            while (pos < operation.size() && digit(operation[pos]))
                ++pos;
            result += operation.substr(fraction, pos - fraction);
        }
        if (pos < operation.size() && (operation[pos] == 'e' || operation[pos] == 'E')) {
            size_t end = pos + 1;
            if (end < operation.size() && (operation[end] == '+' || operation[end] == '-'))
                ++end;
            else if (operation.substr(end).starts_with("−"))
                end += std::string_view("−").size();
            const size_t exponent = end;
            while (end < operation.size() && digit(operation[end]))
                ++end;
            if (end > exponent) {
                result += operation.substr(pos, end - pos);
                pos = end;
            }
        }
    }
    return result;
}
}

ExpressionField::ExpressionField()
    : m_clip(addChild<View>())
    , m_label(m_clip->addChild<Label>())
    , m_angleIndicator(addChild<Label>(tr("Rad")))
{
    setName("expressionRow");
    m_clip->setClipsChildren(true);
    m_label->setName("expression");
    m_label->setFontSize(FontSize);
    m_label->setTextAlignment(Label::TextAlignment::Right);
    m_label->setElide(Label::Elide::Middle);
    m_label->setFontFeatures({{"tnum", 1}});
    m_label->setVerticallyCentered(true);
    m_angleIndicator->setName("radians-indicator");
    m_angleIndicator->setFontSize(11);
    m_angleIndicator->setWeight(600);
    m_angleIndicator->setColor(CalculatorColor::SecondaryText);
    m_angleIndicator->setVisible(false);
}

void ExpressionField::setText(const std::string& text, bool groupDigits)
{
    const auto shown = groupDigits && !text.empty() ? groupOperation(text) : text;
    if (m_label->text() != shown) {
        m_label->setText(shown);
        requestLayout();
    }
}

bool ExpressionField::hasOperation() const
{
    return m_operation && m_operation->isVisible();
}

void ExpressionField::setOperation(const std::string& operation)
{
    if (!m_operation) {
        if (operation.empty())
            return;
        m_operation = m_clip->addChild<Label>();
        m_operation->setName("completed-operation");
        m_operation->setColor(CalculatorColor::SecondaryText);
        m_operation->setFontSize(17);
        m_operation->setFontFeatures({{"tnum", 1}});
        m_operation->setTextAlignment(Label::TextAlignment::Right);
        m_operation->setElide(Label::Elide::Middle);
        m_operation->setVerticallyCentered(true);
    }
    m_operation->setText(operation.empty() ? std::string{} : groupOperation(operation));
    m_operation->setVisible(!operation.empty());
}

void ExpressionField::setRadiansIndicator(bool radians)
{
    if (m_angleIndicator->isVisible() == radians)
        return;
    m_angleIndicator->setVisible(radians);
    requestLayout();
}

void ExpressionField::setError(const char* message)
{
    if (!m_error) {
        if (!message)
            return;
        m_error = addChild<Label>();
        m_error->setName("expression-error");
        m_error->setFontSize(11);
        m_error->setWeight(600);
        m_error->setColor(CalculatorColor::ErrorText);
    }
    const bool visible = message != nullptr;
    if (visible && m_error->text() != message) {
        m_error->setText(message);
        requestLayout();
    }
    if (m_error->isVisible() != visible) {
        m_error->setVisible(visible);
        requestLayout();
    }
}

void ExpressionField::layout()
{
    // Give the native label a bounded line and leave space for the ink
    // at the right edge, including device rounding and font overhang.
    const double margin = Theme::current().largeSpacing;
    double left = margin;
    for (Label* label : {m_angleIndicator, m_error}) {
        if (!label || !label->isVisible())
            continue;
        const SizeF hint = label->sizeHint();
        const double width = std::min(hint.width, geometry().width / 2);
        const double y = std::max(0.0, geometry().height - hint.height - Theme::current().smallSpacing);
        label->setGeometry({left, y, width, hint.height});
        left += width + Theme::current().smallSpacing;
    }
    const double available = std::max(0.0, geometry().width - margin - left);
    m_clip->setGeometry({left, 0, available, geometry().height});
    const double width = std::max(0.0, available - RightInset);
    const double operationHeight = hasOperation() ? OperationHeight : 0;
    if (hasOperation())
        m_operation->setGeometry({0, 0, width, operationHeight});
    m_label->setGeometry({0, operationHeight, width, geometry().height - operationHeight});
}

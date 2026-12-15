// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"

#include <string>

namespace cutefish::ui {
class Label;
}

// The expression being typed, right aligned with an inset. When it
// overflows, the displayed text keeps both ends. The full text is retained.
class ExpressionField : public cutefish::ui::View
{
public:
    static constexpr double FontSize = 30;
    static constexpr double RightInset = 4;
    static constexpr double OperationHeight = 22;

    ExpressionField();

    void setText(const std::string& text, bool groupDigits = false);
    void setOperation(const std::string& operation);
    bool hasOperation() const;
    void setRadiansIndicator(bool radians);
    void setError(const char* message);

    cutefish::ui::Label* label() const { return m_label; }

protected:
    void layout() override;

private:
    // The space between the margins, which clips the label.
    cutefish::ui::View* m_clip;
    cutefish::ui::Label* m_label;
    cutefish::ui::Label* m_angleIndicator;
    cutefish::ui::Label* m_operation = nullptr;
    cutefish::ui::Label* m_error = nullptr;
};

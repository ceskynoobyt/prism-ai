// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - hand-drawn sad Steve empty state (ADR-0017/0021). No AI image generation, ever. */

#pragma once

#include <QWidget>

namespace Ai {

/// Big friendly sad face + CTA for the "no instances yet" state.
class SadSteveWidget : public QWidget
{
    Q_OBJECT
   public:
    explicit SadSteveWidget(QWidget* parent = nullptr);
};

}  // namespace Ai

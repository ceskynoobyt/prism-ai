// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - default HIG-flavored theme with lime accent (ADR-0002/0003). */

#pragma once

#include "FusionTheme.h"

class PrismAITheme : public ITheme
{
   public:
    virtual ~PrismAITheme() {}

    QString id() override;
    QString name() override;
    QString tooltip() override;
    QString qtTheme() override;
    bool hasStyleSheet() override { return true; }
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    QColor fadeColor() override { return QColor(0, 0, 0); }
    double fadeAmount() override { return 0.4; }

   private:
    /// Shared HIG-ish layout/typography sheet applied on top of the palette.
    static QString higSheet();
};

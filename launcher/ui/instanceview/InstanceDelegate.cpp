// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "InstanceDelegate.h"
#include <QApplication>
#include <QDebug>
#include <QPainter>
#include <QTextLayout>

#include "minecraft/MinecraftInstance.h"
#include <QTextOption>
#include <QtMath>
#include <QPainterPath>

#include <QIcon>
#include <QTextEdit>
#include "BaseInstance.h"
#include "InstanceList.h"

// Origin: Qt
static void viewItemTextLayout(QTextLayout& textLayout, int lineWidth, qreal& height, qreal& widthUsed)
{
    height = 0;
    widthUsed = 0;
    textLayout.beginLayout();
    QString str = textLayout.text();
    while (true) {
        QTextLine line = textLayout.createLine();
        if (!line.isValid())
            break;
        if (line.textLength() == 0)
            break;
        line.setLineWidth(lineWidth);
        line.setPosition(QPointF(0, height));
        height += line.height();
        widthUsed = qMax(widthUsed, line.naturalTextWidth());
    }
    textLayout.endLayout();
}

ListViewDelegate::ListViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

// Prism AI fork: card-style selection (rounded lime cell over dark surface)
void drawSelectionRect(QPainter* painter, const QStyleOptionViewItem& option, const QRect& rect)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    if (option.state & QStyle::State_Selected) {
        painter->fillRect(rect, option.palette.brush(QPalette::Highlight));
    } else {
        QColor bg = option.palette.color(QPalette::Base);
        bg.setAlpha(140);
        painter->fillRect(rect, QBrush(bg));
    }
}

void drawBadges(QPainter* painter, const QStyleOptionViewItem& option, BaseInstance* instance, QIcon::Mode mode, QIcon::State state)
{
    QList<QString> pixmaps;
    if (instance->isRunning()) {
        pixmaps.append("status-running");
    } else if (instance->hasCrashed() || instance->hasVersionBroken()) {
        pixmaps.append("status-bad");
    }

    static const int itemSide = 24;
    static const int spacing = 1;
    const int itemsPerRow = qMax(1, qFloor(double(option.rect.width() + spacing) / double(itemSide + spacing)));
    const int rows = qCeil((double)pixmaps.size() / (double)itemsPerRow);
    QListIterator<QString> it(pixmaps);
    painter->translate(option.rect.topLeft());
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < itemsPerRow; ++x) {
            if (!it.hasNext()) {
                return;
            }
            // FIXME: inject this.
            auto icon = QIcon::fromTheme(it.next());
            // opt.icon.paint(painter, iconbox, Qt::AlignCenter, mode, state);
            const QPixmap pixmap;
            // itemSide
            QRect badgeRect(option.rect.width() - x * itemSide + qMax(x - 1, 0) * spacing - itemSide,
                            y * itemSide + qMax(y - 1, 0) * spacing, itemSide, itemSide);
            icon.paint(painter, badgeRect, Qt::AlignCenter, mode, state);
        }
    }
    painter->translate(-option.rect.topLeft());
}

static QSize viewItemTextSize(const QStyleOptionViewItem* option)
{
    QStyle* style = option->widget ? option->widget->style() : QApplication::style();
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    QTextLayout textLayout;
    textLayout.setTextOption(textOption);
    textLayout.setFont(option->font);
    textLayout.setText(option->text);
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, option, option->widget) + 1;
    QRect bounds(0, 0, 100 - 2 * textMargin, 600);
    qreal height = 0, widthUsed = 0;
    viewItemTextLayout(textLayout, bounds.width(), height, widthUsed);
    const QSize size(qCeil(widthUsed), qCeil(height));
    return QSize(size.width() + 2 * textMargin, size.height());
}

// Prism AI fork: bento card geometry — all visuals live here, painted from the
// model/palette so every state (hover/selected/running/broken) renders right.
namespace cardgeo {
constexpr int kCardW = 224;
constexpr int kCoverH = 128;
constexpr int kMetaH = 66;
constexpr int kPad = 10;   // outer gap around each card
constexpr int kRadius = 14;
}

static QColor cardPaletteBg(const QPalette& pal)
{
    return pal.color(QPalette::Base);
}

void ListViewDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    using namespace cardgeo;
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    painter->save();
    painter->setClipRect(opt.rect);

    const bool selected = opt.state & QStyle::State_Selected;
    const bool hovered = opt.state & QStyle::State_MouseOver;

    // card body inside the item rect, with an outer pad for grid breathing room
    QRect card = opt.rect.adjusted(kPad, kPad, -kPad, -kPad);
    QRect cover(card.left(), card.top(), card.width(), kCoverH);
    QRect meta(cover.left(), cover.bottom(), card.width(), kMetaH);
    meta.setHeight(card.bottom() - meta.top());

    // shadow-ish soft base
    painter->setRenderHint(QPainter::Antialiasing, true);

    // hover/selected card fill (cells sit on the grouped dark background)
    QColor fill = opt.palette.color(QPalette::Base);
    QColor border = QColor("#262a31");
    if (hovered && !selected) {
        fill = fill.lighter(112);
    }
    if (selected) {
        fill = QColor("#243319"); // lime-tinted cell
        border = QColor("#9ed04c");
    }
    painter->setBrush(fill);
    painter->setPen(QPen(border, selected ? 2 : 1));
    painter->drawRoundedRect(card, kRadius, kRadius);

    {
        QIcon::Mode mode = QIcon::Normal;
        if (!(opt.state & QStyle::State_Enabled)) {
            mode = QIcon::Disabled;
        } else if (selected) {
            mode = QIcon::Selected;
        }
        QPainterPath coverPath;
        coverPath.addRoundedRect(QRectF(cover), kRadius, kRadius);
        painter->setClipPath(coverPath, Qt::IntersectClip);
        painter->fillRect(cover, QColor("#15171c"));
        opt.icon.paint(painter, cover, Qt::AlignCenter, mode, QIcon::Off);
        painter->setClipping(false);
    }

    // ---- status badge: running = lime dot, broken = red dot (top-right) ----
    auto instance = (BaseInstance*)index.data(InstanceList::InstancePointerRole).value<void*>();
    if (instance) {
        QColor statusColor;
        if (instance->isRunning()) {
            statusColor = QColor("#9ed04c");
        } else if (instance->hasCrashed() || instance->hasVersionBroken()) {
            statusColor = QColor("#ff6b6b");
        }
        if (statusColor.isValid()) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(statusColor);
            painter->drawEllipse(cover.topRight() - QPoint(18, 18), 5, 5);
        }
    }

    // ---- meta: name (bold, elided) + version subline (dim) ----
    const QString name = index.data().toString();
    QFont nameFont = opt.font;
    nameFont.setBold(true);
    nameFont.setPointSizeF(qMax(10.5, nameFont.pointSizeF() + 0.5));
    QFont metaFont = opt.font;
    metaFont.setPointSizeF(qMax(8.5, metaFont.pointSizeF() - 0.5));

    QRect textRect = meta.adjusted(12, 8, -12, -6);
    QFontMetricsF nameFm(nameFont);
    QFontMetricsF metaFm(metaFont);

    painter->setFont(nameFont);
    const QString elidedName = nameFm.elidedText(name, Qt::ElideRight, textRect.width());
    painter->setPen(selected ? QColor("#dcf3aa") : opt.palette.color(QPalette::Text));
    painter->drawText(QRect(textRect.left(), textRect.top(), textRect.width(), nameFm.height()),
                      Qt::AlignLeft | Qt::AlignVCenter, elidedName);

    painter->setFont(metaFont);
    QString sub = tr("Instance");
    if (auto* mcInst = qobject_cast<MinecraftInstance*>(instance)) {
        // getStatusbarDescription is virtual: resolves lazily for any flavor
        const QString desc = mcInst->getStatusbarDescription();
        const int cut = desc.indexOf(',');
        sub = cut > 0 ? desc.left(cut) : desc;
    }
    const QString elidedSub = metaFm.elidedText(sub, Qt::ElideRight, textRect.width());
    painter->setPen(opt.palette.color(QPalette::PlaceholderText));
    painter->drawText(QRect(textRect.left(), textRect.top() + nameFm.height() + 2, textRect.width(), metaFm.height()),
                      Qt::AlignLeft | Qt::AlignVCenter, elidedSub);

    painter->restore();
}

QSize ListViewDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    (void)option;
    (void)index;
    return QSize(cardgeo::kCardW + 2 * cardgeo::kPad,
                 cardgeo::kCoverH + cardgeo::kMetaH + 2 * cardgeo::kPad);
}

class NoReturnTextEdit : public QTextEdit {
    Q_OBJECT
   public:
    explicit NoReturnTextEdit(QWidget* parent) : QTextEdit(parent)
    {
        setTextInteractionFlags(Qt::TextEditorInteraction);
        setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
    }
    bool event(QEvent* event) override
    {
        auto eventType = event->type();
        if (eventType == QEvent::KeyPress || eventType == QEvent::KeyRelease) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            auto key = keyEvent->key();
            if ((key == Qt::Key_Return || key == Qt::Key_Enter) && eventType == QEvent::KeyPress) {
                emit editingDone();
                return true;
            }
            if (key == Qt::Key_Tab) {
                return true;
            }
        }
        return QTextEdit::event(event);
    }
   signals:
    void editingDone();
};

void ListViewDelegate::updateEditorGeometry(QWidget* editor,
                                            const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    const int iconSize = 48;
    QRect textRect = option.rect;
    textRect.adjust(0, iconSize + 5, 0, 0);
    editor->setGeometry(textRect);
}

void ListViewDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto text = index.data(Qt::EditRole).toString();
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    realEditor->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    realEditor->append(text);
    realEditor->selectAll();
    realEditor->document()->clearUndoRedoStacks();
}

void ListViewDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    QString text = realEditor->toPlainText();
    const auto before = model->data(index).toString();
    if (model->setData(index, text)) {
        emit textChanged(before, model->data(index).toString());
    }
}

QWidget* ListViewDelegate::createEditor(QWidget* parent,
                                        [[maybe_unused]] const QStyleOptionViewItem& option,
                                        [[maybe_unused]] const QModelIndex& index) const
{
    auto editor = new NoReturnTextEdit(parent);
    connect(editor, &NoReturnTextEdit::editingDone, this, &ListViewDelegate::editingDone);
    return editor;
}

void ListViewDelegate::editingDone()
{
    NoReturnTextEdit* editor = qobject_cast<NoReturnTextEdit*>(sender());
    emit commitData(editor);
    emit closeEditor(editor);
}

#include "InstanceDelegate.moc"

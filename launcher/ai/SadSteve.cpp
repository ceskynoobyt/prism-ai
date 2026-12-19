// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - sad Steve empty state implementation (hand-drawn SVG, ADR-0021). */

#include "ai/SadSteve.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QVBoxLayout>

namespace Ai {

// Hand-drawn 8x8-ish pixel face scaled up; lime-green accents match the theme.
static const char* kSadSteveSvg = R"(
<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>
  <!-- skin -->
  <rect x='2' y='1' width='12' height='12' fill='#c79a6b'/>
  <!-- hair top -->
  <rect x='2' y='1' width='12' height='3' fill='#5b3a1e'/>
  <!-- sad eyes -->
  <rect x='4' y='6' width='2' height='2' fill='#3d2b1f'/>
  <rect x='10' y='6' width='2' height='2' fill='#3d2b1f'/>
  <!-- eyebrow droops (sad) -->
  <rect x='4' y='5' width='2' height='1' fill='#4a3018'/>
  <rect x='11' y='5' width='1' height='1' fill='#4a3018'/>
  <!-- frown -->
  <rect x='6' y='10' width='4' height='1' fill='#7a5230'/>
  <rect x='5' y='9' width='1' height='1' fill='#7a5230'/>
  <rect x='10' y='9' width='1' height='1' fill='#7a5230'/>
  <!-- single tear -->
  <rect x='4' y='8' width='1' height='2' fill='#6fb7d9'/>
</svg>)";

SadSteveWidget::SadSteveWidget(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(14);

    auto* face = new QLabel(this);
    face->setPixmap(QPixmap(kSadSteveSvg).scaled(160, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    face->setAlignment(Qt::AlignCenter);
    layout->addWidget(face);

    auto* title = new QLabel(tr("No instances yet"), this);
    title->setAlignment(Qt::AlignCenter);
    QFont big = title->font();
    big.setPointSize(big.pointSize() + 6);
    big.setBold(true);
    title->setFont(big);
    layout->addWidget(title);

    auto* sub = new QLabel(tr("Create an instance to start playing — or ask the assistant to build one for you."), this);
    sub->setAlignment(Qt::AlignCenter);
    sub->setWordWrap(true);
    layout->addWidget(sub);

    auto* cta = new QPushButton(tr("Create instance"), this);
    cta->setDefault(true);
    // centered under the text
    auto* row = new QWidget(this);
    auto* rowLayout = new QHBoxLayout(row);
    rowLayout->addStretch();
    rowLayout->addWidget(cta);
    rowLayout->addStretch();
    layout->addWidget(row);

    // reuse the launcher's add-instance action if available: emit through parent MainWindow
    connect(cta, &QPushButton::clicked, this, [this]() {
        auto* win = qobject_cast<QMainWindow*>(window());
        if (win && win->metaObject()->indexOfSlot("on_actionAddInstance_triggered()") >= 0) {
            QMetaObject::invokeMethod(win, "on_actionAddInstance_triggered");
        }
    });
}

}  // namespace Ai

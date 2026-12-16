// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef FLOW_CANVAS_SIZES_H
#define FLOW_CANVAS_SIZES_H

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QStandardItemModel>
#include <cmath>

namespace FlowCanvasSizes
{
inline void setPixelStep(QDoubleSpinBox *field, QComboBox *units, int pixels)
{
    const double normalStep = field->singleStep();
    auto update = [field, pixels, normalStep](int index) {
        field->setSingleStep(index == pixels ? 64.0 : normalStep);
    };
    update(units->currentIndex());
    QObject::connect(units, QOverload<int>::of(&QComboBox::currentIndexChanged), field, update);
}

inline void addGroup(QComboBox *box, const QString &title, int area)
{
    auto *header = new QStandardItem(title);
    header->setFlags(Qt::NoItemFlags);
    QFont font = box->font();
    font.setBold(true);
    header->setFont(font);
    static_cast<QStandardItemModel *>(box->model())->appendRow(header);

    const QSize ratios[] = {{1,1}, {5,4}, {4,3}, {3,2}, {16,9}, {2,1},
                            {4,5}, {3,4}, {2,3}, {9,16}, {1,2}};
    for (const QSize &ratio : ratios) {
        const int scale = qRound(std::sqrt(double(area) / (ratio.width() * ratio.height())));
        const QSize size = ratio * scale;
        box->addItem(QStringLiteral("%1:%2   %3 × %4 px")
                         .arg(ratio.width()).arg(ratio.height()).arg(size.width()).arg(size.height()),
                     size);
    }
}
}
#endif

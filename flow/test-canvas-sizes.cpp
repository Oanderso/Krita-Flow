// SPDX-License-Identifier: GPL-2.0-or-later
#include "../libs/ui/widgets/FlowCanvasSizes.h"
#include <QApplication>
#include <QKeyEvent>
#include <cassert>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QComboBox units;
    units.addItems({"px", "cm"});
    QDoubleSpinBox field;
    field.setRange(1, 100000000);
    field.setDecimals(0);
    field.setValue(1000);
    FlowCanvasSizes::setPixelStep(&field, &units, 0);
    field.show();
    field.setFocus();
    app.processEvents();
    auto press = [&](int key, int expected) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(&field, &event);
        assert(field.value() == expected);
    };
    press(Qt::Key_Up, 1064);
    press(Qt::Key_Down, 1000);
    units.setCurrentIndex(1);
    press(Qt::Key_Up, 1001);
    units.setCurrentIndex(0);
    press(Qt::Key_Down, 937);
    field.setValue(32);
    press(Qt::Key_Down, 1);

    QComboBox box;
    box.setModel(new QStandardItemModel(&box));
    box.addItem("Custom");
    for (int area : {1000000, 1500000}) {
        const int header = box.count();
        FlowCanvasSizes::addGroup(&box, QString::number(area), area);
        assert(box.count() == header + 12);
        assert(!(box.model()->flags(box.model()->index(header, 0)) & Qt::ItemIsEnabled));
        for (int i = header + 1; i < box.count(); ++i) {
            const QSize size = box.itemData(i).toSize();
            const QString ratio = box.itemText(i).section(' ', 0, 0);
            assert(size.width() * ratio.section(':', 1).toInt() ==
                   size.height() * ratio.section(':', 0, 0).toInt());
            assert(std::abs(size.width() * size.height() - area) < area * 0.015);
            assert(box.findData(size.transposed()) > header);
            assert(box.findData(size) == i);
        }
    }
    std::cout << "Pixel steps, unit changes, lower bound and 22 canvas presets passed\n";
}

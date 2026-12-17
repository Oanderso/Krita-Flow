// SPDX-License-Identifier: GPL-2.0-or-later
#include "../libs/ui/FlowControls.h"
#include <QApplication>
#include <cassert>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    for (const QRect bounds : {QRect(0,8,1200,720), QRect(0,76,290,120), QRect(0,8,0,0)}) {
        const QPoint end = bounds.topLeft() + QPoint(bounds.width(),bounds.height());
        for (auto p : {bounds.topLeft(),bounds.topLeft() + QPoint(bounds.width()/2,bounds.height()/2),end}) {
            const auto saved = FlowControls::normalized(p,bounds);
            assert(FlowControls::restore(saved,bounds) == p);
        }
        assert(FlowControls::restore(QPointF(-1,-1),bounds) == bounds.topLeft());
        assert(FlowControls::restore(QPointF(2,2),bounds) == end);
    }
    QFrame frame;
    frame.setObjectName("FlowSurface");
    frame.resize(60,480);
    FlowControls::styleRail(&frame);
    auto *handle = FlowControls::handle(&frame,"Move");
    assert(!handle->icon().isNull());
    assert(handle->icon().pixmap(24,24).toImage().pixelColor(12,8).alpha()>100);
    QSlider slider(Qt::Vertical,&frame);
    slider.setGeometry(6,50,48,300);
    slider.setValue(50);
    QImage image(frame.size(),QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    frame.render(&image,QPoint(),QRegion(),QWidget::DrawChildren);
    const auto background = image.pixelColor(30,450);
    assert(background.alpha()==179 && background.red()==background.blue());
    for (int y=55; y<345; ++y) {
        const auto color = image.pixelColor(30,y);
        assert(color.red()==color.green() && color.green()==color.blue());
    }
    std::cout << "Drag bounds, grip rendering, panel alpha and neutral slider passed\n";
}

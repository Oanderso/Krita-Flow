// SPDX-License-Identifier: GPL-2.0-or-later
#include "../libs/ui/FlowControls.h"
#include <QApplication>
#include "../libs/ui/FlowIcons.h"
#include "../libs/ui/input/FlowCanvasInput.h"
#include <QTemporaryDir>
#include <cassert>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir config;
    assert(config.isValid());
    QCoreApplication::setOrganizationName("FlowTests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,config.path());
    for (int i=FlowIcons::Brush; i<=FlowIcons::Done; ++i) {
        auto icon = FlowIcons::icon(static_cast<FlowIcons::Symbol>(i)).pixmap(26,26).toImage();
        int ink = 0;
        for (int y=0; y<icon.height(); ++y)
            for (int x=0; x<icon.width(); ++x)
                ink += icon.pixelColor(x,y).alpha()>64;
        assert(ink>35);
    }
    FlowCanvasInput input;
    int presses=0, edits=0;
    auto send = [&](QEvent::Type type, Qt::MouseButton b, int x) {
        QMouseEvent e(type,QPointF(x,10),b,type==QEvent::MouseButtonRelease ? Qt::NoButton : b,Qt::NoModifier);
        return input.filter(&e,[&] { ++presses; },[&](QPointF pt, bool twice) {
            if (pt.x()>50) return false;
            if (twice) ++edits;
            return true;
        });
    };
    assert(send(QEvent::MouseButtonPress,Qt::MiddleButton,10));
    assert(send(QEvent::MouseButtonPress,Qt::MiddleButton,10));
    assert(send(QEvent::MouseButtonRelease,Qt::MiddleButton,10));
    assert(presses==1);
    assert(send(QEvent::MouseMove,Qt::MiddleButton,10));
    assert(send(QEvent::MouseMove,Qt::MiddleButton,10));
    assert(presses==2);
    assert(send(QEvent::MouseButtonRelease,Qt::MiddleButton,10));
    QSettings().setValue("Flow/middlePen",false);
    assert(!send(QEvent::MouseButtonPress,Qt::MiddleButton,10));
    assert(!send(QEvent::MouseButtonRelease,Qt::MiddleButton,10));
    assert(send(QEvent::MouseButtonPress,Qt::LeftButton,10));
    assert(send(QEvent::MouseButtonRelease,Qt::LeftButton,10));
    assert(send(QEvent::MouseButtonDblClick,Qt::LeftButton,10));
    assert(send(QEvent::MouseButtonRelease,Qt::LeftButton,10));
    assert(!send(QEvent::MouseButtonDblClick,Qt::LeftButton,100));
    assert(edits==1);
    std::cout << "18 icon renders, middle toggles, pan fallback and reference hit tests passed\n";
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

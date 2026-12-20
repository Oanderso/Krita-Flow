// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QIcon>
#include <QPainter>
#include <QPainterPath>

namespace FlowIcons {
enum Symbol { Brush, Eraser, Fill, Gradient, Transform, Lasso, Move, Tools, Layers, References, New, Open, Close, Save,
              SaveAs, Import, Reference, Settings, Keyboard, Classic, Trash, Done };

inline QIcon icon(Symbol symbol)
{
    QPixmap bitmap(96,96);
    bitmap.fill(Qt::transparent);
    QPainter p(&bitmap);
    p.scale(4,4);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(245,245,245),1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    auto line = [&](int x,int y,int a,int b) { p.drawLine(x,y,a,b); };
    auto box = [&](int x,int y,int w,int h) { p.drawRoundedRect(QRectF(x,y,w,h),1.5,1.5); };
    auto path = [&](std::initializer_list<QPoint> points) {
        p.drawPolyline(points.begin(),int(points.size()));
    };
    auto plus = [&] { line(15,18,21,18); line(18,15,18,21); };
    switch (symbol) {
    case Brush: {
        QPainterPath tip;
        tip.moveTo(8,13); tip.cubicTo(2,13,6,19,2,21);
        tip.cubicTo(10,22,12,18,11,16); tip.closeSubpath();
        p.fillPath(tip,p.pen().color());
        path({{8,13},{19,3},{21,3},{21,5},{11,16},{8,13}});
        break;
    }
    case Eraser:
        path({{3,14},{14,3},{21,10},{11,20},{9,20},{3,14}});
        line(8,9,15,16); line(10,20,22,20); break;
    case Fill:
        path({{2,12},{11,3},{20,12},{11,21},{2,12}});
        line(3,12,19,12); line(5,2,11,9);
        p.setBrush(p.pen().color()); p.drawEllipse(QRectF(18,16,3,4)); break;
    case Gradient: {
        QLinearGradient ramp(3,0,21,0);
        ramp.setColorAt(0,QColor(50,50,50));
        ramp.setColorAt(1,Qt::white);
        p.setBrush(ramp);
        box(3,5,18,14);
        break;
    }
    case Transform:
        box(5,5,14,14);
        p.setBrush(Qt::white);
        for (int x : {3,17}) for (int y : {3,17}) box(x,y,4,4);
        break;
    case Lasso: {
        QPainterPath loop;
        loop.moveTo(9,21);
        loop.cubicTo(2,19,15,12,9,12);
        loop.cubicTo(-6,14,13,-3,20,7);
        loop.cubicTo(25,16,9,20,6,15);
        p.drawPath(loop);
        break;
    }
    case Move:
        line(2,12,22,12); line(12,2,12,22);
        path({{5,9},{2,12},{5,15}});
        path({{19,9},{22,12},{19,15}});
        path({{9,5},{12,2},{15,5}});
        path({{9,19},{12,22},{15,19}});
        break;
    case Tools:
        for (int x : {3,14}) for (int y : {3,14}) box(x,y,7,7);
        break;
    case Layers:
        path({{2,7},{12,2},{22,7},{12,12},{2,7}});
        for (int y : {12,16}) path({{2,y},{12,y+5},{22,y}});
        break;
    case References: case Reference:
        box(3,3,16,13); p.drawEllipse(QPoint(8,7),1,1);
        path({{4,14},{9,10},{12,13},{15,9},{19,13}});
        if (symbol==References) path({{7,20},{22,20},{22,7}});
        else { line(20,15,20,21); line(17,18,23,18); }
        break;
    case New: case Import:
        path({{11,21},{4,21},{4,3},{14,3},{19,8},{19,11}});
        path({{13,3},{13,9},{19,9}});
        if (symbol==New) plus();
        else { line(10,16,22,16); path({{14,12},{10,16},{14,20}}); }
        break;
    case Open:
        path({{2,19},{2,5},{9,5},{11,8},{20,8},{20,11}});
        path({{2,19},{6,11},{22,11},{19,19},{2,19}}); break;
    case Close: line(5,5,19,19); line(19,5,5,19); break;
    case Save: case SaveAs:
        path({{12,21},{3,21},{3,3},{17,3},{21,7},{21,12}});
        box(7,3,9,6); path({{7,21},{7,14},{12,14}});
        if (symbol==SaveAs) plus();
        else path({{12,14},{17,14},{17,21},{21,21},{21,12}});
        break;
    case Settings:
        for (int y : {5,12,19}) {
            int x = y==12 ? 15 : 8;
            line(2,y,x-3,y); line(x+3,y,22,y); p.drawEllipse(QPoint(x,y),2,2);
        }
        break;
    case Keyboard:
        box(2,5,20,14);
        for (int x : {6,10,14,18}) for (int y : {9,12}) p.drawPoint(x,y);
        line(8,16,16,16); break;
    case Classic: box(2,4,20,16); line(2,8,22,8); line(16,8,16,20); break;
    case Trash: box(6,7,12,14); line(4,6,20,6); line(10,3,14,3);
        line(10,11,10,17); line(14,11,14,17); break;
    case Done: path({{3,12},{9,18},{21,5}}); break;
    }
    p.end();
    return QIcon(bitmap);
}
}

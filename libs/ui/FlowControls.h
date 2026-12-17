// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFrame>
#include <QVariant>
#include <QPainter>
#include <QSlider>
#include <QToolButton>

namespace FlowControls {
constexpr int bottom = 18;

inline QToolButton *handle(QWidget *parent, const QString &title)
{
    auto *b = new QToolButton(parent);
    b->setAccessibleName(title);
    b->setToolTip(title);
    b->setFocusPolicy(Qt::NoFocus);
    b->setProperty("flow", true);
    b->setFixedSize(38, 38);
    QPixmap dots(48, 48);
    dots.fill(Qt::transparent);
    QPainter p(&dots);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(224,224,224));
    for (int x : {10,24,38})
        for (int y : {17,31}) p.drawEllipse(QPoint(x,y),4,4);
    p.end();
    b->setIcon(QIcon(dots));
    b->setIconSize(QSize(24,24));
    b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    return b;
}

inline void styleRail(QFrame *rail)
{
    rail->setStyleSheet(QStringLiteral(
        "QFrame#FlowSurface { background:rgba(40,40,40,179);border:none;border-radius:12px; }"
        "QLabel { color:white;background:transparent;font-size:12px; }"
        "QToolButton { background:transparent;border:none; }"
        "QToolButton:pressed { background:#666; }"
        "QSlider { background:transparent; }"
        "QSlider::groove:vertical {width:6px;background:#777;border-radius:3px;}"
        "QSlider::sub-page:vertical {background:#777;border-radius:3px;}"
        "QSlider::add-page:vertical {background:#ddd;border-radius:3px;}"
        "QSlider::handle:vertical {height:24px;margin:0 -9px;background:white;border-radius:12px;}"));
}

inline QPointF normalized(QPoint point, const QRect &bounds)
{
    return QPointF(qBound(0.,double(point.x()-bounds.x())/qMax(1,bounds.width()),1.),
                   qBound(0.,double(point.y()-bounds.y())/qMax(1,bounds.height()),1.));
}

inline QPoint restore(QPointF point, const QRect &bounds)
{
    return bounds.topLeft() + QPoint(qRound(qBound(0.,point.x(),1.)*bounds.width()),
                                     qRound(qBound(0.,point.y(),1.)*bounds.height()));
}
}

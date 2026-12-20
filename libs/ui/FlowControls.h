// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFrame>
#include <QBoxLayout>
#include <QLabel>
#include <QVariant>
#include <QPainter>
#include <QSlider>
#include <QToolButton>

namespace FlowControls {
constexpr int bottom = 18;
constexpr int thickness = 60;
constexpr int buttonSize = 46;

inline void orient(QBoxLayout *layout, bool vertical, bool brushRail)
{
    layout->setDirection(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    const int padding = (thickness-buttonSize)/2;
    if (brushRail) {
        if (vertical) layout->setContentsMargins(2,4,2,14);
        else layout->setContentsMargins(4,2,14,2);
    } else layout->setContentsMargins(padding,padding,padding,padding);
    for (int i=0;i<layout->count();++i) {
        auto *w = layout->itemAt(i)->widget();
        if (!w) continue;
        if (auto *slider = qobject_cast<QSlider*>(w)) {
            slider->setOrientation(vertical ? Qt::Vertical : Qt::Horizontal);
            slider->setMinimumSize(vertical ? QSize(52,48) : QSize(48,52));
            slider->setMaximumSize(vertical ? QSize(52,QWIDGETSIZE_MAX) : QSize(QWIDGETSIZE_MAX,52));
            slider->setSizePolicy(vertical ? QSizePolicy::Fixed : QSizePolicy::Expanding,
                                  vertical ? QSizePolicy::Expanding : QSizePolicy::Fixed);
        }
        layout->setAlignment(w,vertical ? Qt::AlignHCenter : Qt::AlignVCenter);
    }
    layout->invalidate();
    layout->activate();
}

inline QToolButton *handle(QWidget *parent, const QString &title)
{
    auto *b = new QToolButton(parent);
    b->setAccessibleName(title);
    b->setToolTip(title);
    b->setFocusPolicy(Qt::NoFocus);
    b->setProperty("flow", true);
    b->setFixedSize(buttonSize, buttonSize);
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
        "QSlider::groove:vertical {width:18px;background:#777;border-radius:9px;}"
        "QSlider::groove:horizontal {height:18px;background:#777;border-radius:9px;}"
        "QSlider::sub-page:horizontal {background:#ddd;border-radius:9px;}"
        "QSlider::add-page:horizontal {background:#777;border-radius:9px;}"
        "QSlider::handle:horizontal {width:44px;margin:-13px 0;background:white;border-radius:22px;}"
        "QSlider::sub-page:vertical {background:#777;border-radius:9px;}"
        "QSlider::add-page:vertical {background:#ddd;border-radius:9px;}"
        "QSlider::handle:vertical {height:44px;margin:0 -13px;background:white;border-radius:22px;}"));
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

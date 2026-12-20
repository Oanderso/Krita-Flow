// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFrame>
#include <QBoxLayout>
#include <QLabel>
#include <QVariant>
#include <QPainter>
#include <QMouseEvent>
#include <QSlider>
#include <QStyle>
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
        "QSlider { background:transparent; }"));
}

// Android styles can replace the groove and thumb metrics. Use the same
// geometry to draw the control and map drags across its entire touch area.
class BrushSlider final : public QSlider
{
    static constexpr int radius = 22;
    int offset = 0;
    bool vertical() const { return orientation()==Qt::Vertical; }
    int span() const { return qMax(1,(vertical() ? height() : width())-2*radius); }
    int axis(const QPoint &p) const { return vertical() ? height()-p.y() : p.x(); }
    int center() const {
        return radius + QStyle::sliderPositionFromValue(minimum(),maximum(),sliderPosition(),span());
    }
    void drag(const QPoint &p) {
        setSliderPosition(QStyle::sliderValueFromPosition(minimum(),maximum(),axis(p)-offset-radius,span()));
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (vertical()) {
            painter.translate(width()/2.0,height());
            painter.rotate(-90);
        } else painter.translate(0,height()/2.0);
        painter.setPen(QPen(QColor(122,122,122),18,Qt::SolidLine,Qt::RoundCap));
        painter.drawLine(radius,0,radius+span(),0);
        painter.setPen(QPen(QColor(220,220,220),18,Qt::SolidLine,Qt::RoundCap));
        painter.drawLine(radius,0,center(),0);
        painter.setPen(QPen(QColor(65,65,65),1));
        painter.setBrush(Qt::white);
        painter.drawEllipse(QPoint(center(),0),radius,radius);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton) { e->ignore(); return; }
        offset = axis(e->pos())-center();
        if (qAbs(offset)>radius) offset=0;
        setSliderDown(true);
        drag(e->pos());
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (isSliderDown()) drag(e->pos());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton || !isSliderDown()) return;
        drag(e->pos());
        setSliderDown(false);
    }
public:
    using QSlider::QSlider;
};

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

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QApplication>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QSettings>
#include <QTabletEvent>
#include <QTouchEvent>

// Only inspect canvas input. Keep navigation and strokes in the native matcher.
class FlowCanvasInput
{
    QElapsedTimer tap;
    QPointF origin;
    QEvent::Type source = QEvent::None;
    QEvent::Type captured = QEvent::None;
    bool middleHeld = false;

public:
    template<class Toggle, class Edit>
    bool filter(QEvent *event, Toggle toggle, Edit edit)
    {
        const auto type = event->type();
        const bool touch = type == QEvent::TouchBegin;
        const bool tablet = type == QEvent::TabletPress || type == QEvent::TabletRelease;
        const bool mouse = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick
                           || type == QEvent::MouseButtonRelease;
        if (type == QEvent::TouchCancel || type == QEvent::FocusOut) {
            tap.invalidate();
            captured = QEvent::None;
            middleHeld = false;
        }
        // Some tablet backends report the barrel only in the held-button mask.
        if (type == QEvent::TabletMove || type == QEvent::MouseMove) {
            const auto buttons = type == QEvent::TabletMove
                ? static_cast<QTabletEvent*>(event)->buttons() : static_cast<QMouseEvent*>(event)->buttons();
            if (buttons.testFlag(Qt::MiddleButton)) {
                if (!middleHeld && QSettings().value("Flow/middlePen",true).toBool()) {
                    middleHeld = true;
                    toggle();
                }
                if (middleHeld && !buttons.testFlag(Qt::LeftButton)) return true;
            } else if (middleHeld) {
                middleHeld = false;
            }
        }
        if (captured != QEvent::None) {
            if (type == captured) { captured = QEvent::None; return true; }
            if ((captured == QEvent::TouchEnd && type == QEvent::TouchUpdate)
                || (captured == QEvent::TabletRelease && type == QEvent::TabletMove)
                || (captured == QEvent::MouseButtonRelease && type == QEvent::MouseMove)) return true;
        }
        if (type == QEvent::TouchUpdate && static_cast<QTouchEvent*>(event)->touchPoints().size() > 1)
            tap.invalidate();
        if (!touch && !tablet && !mouse) return false;

        QPointF point;
        if (touch) {
            const auto points = static_cast<QTouchEvent*>(event)->touchPoints();
            if (points.size() != 1) { tap.invalidate(); return false; }
            point = points.first().pos();
        } else {
            auto button = tablet ? static_cast<QTabletEvent*>(event)->button()
                                 : static_cast<QMouseEvent*>(event)->button();
            const bool release = type == QEvent::TabletRelease || type == QEvent::MouseButtonRelease;
            if (button == Qt::MiddleButton) {
                if (release) {
                    const bool handled = middleHeld;
                    middleHeld = false;
                    return handled;
                }
                if (!QSettings().value("Flow/middlePen",true).toBool()) return false;
                if (!middleHeld) toggle();
                middleHeld = true;
                return true;
            }
            if (release || button != Qt::LeftButton) return false;
            point = tablet ? static_cast<QTabletEvent*>(event)->posF()
                           : static_cast<QMouseEvent*>(event)->localPos();
        }
        const auto kind = touch ? QEvent::TouchBegin : tablet ? QEvent::TabletPress : QEvent::MouseButtonPress;
        const bool twice = type == QEvent::MouseButtonDblClick ||
            (source == kind && tap.isValid() && tap.elapsed() <= QApplication::doubleClickInterval()
             && (origin-point).manhattanLength() <= 2*QApplication::startDragDistance());
        if (edit(point, twice)) {
            if (twice) tap.invalidate();
            else { source = kind; origin = point; tap.start(); }
            captured = touch ? QEvent::TouchEnd : tablet ? QEvent::TabletRelease : QEvent::MouseButtonRelease;
            return true;
        }
        source = kind;
        origin = point;
        tap.start();
        return false;
    }
};

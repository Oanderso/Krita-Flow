/*
 * SPDX-FileCopyrightText: 2022 Sharaf Zaman <shzam@sdf.org>
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#ifndef __KISTOUCHGESTUREACTION_H_
#define __KISTOUCHGESTUREACTION_H_

#include "kis_abstract_input_action.h"
#include "FlowBrushGesture.h"
#include <QPointF>
#include <QPointer>
class FlowSizePreview;

class KisTouchGestureAction : public KisAbstractInputAction
{
public:
    enum Shortcut {
        UndoActionShortcut,
        RedoActionShortcut,
        ToggleCanvasOnlyShortcut,
        ToggleEraserMode,
        ResetDisplay,
        PreviousPresetShortcut,
        ColorSampler,
        Deselect,
        NextLayer,
        PreviousLayer,
        FreehandBrush,
        KisToolSelectContiguous,
        KisToolMove,
        KisToolTransform,
        ToggleEraserPreset,
        FlowAdjustBrush,
        FlowHideControls,
    };

    KisTouchGestureAction();

    void begin(int shortcut, QEvent *event) override;
    void end(QEvent *event) override;
    void inputEvent(QEvent *event) override;

    int priority() const override;

private:
    int m_shortcut{-1};
    FlowBrushGesture m_flowGesture;
    QPointF m_flowOrigin;
    bool m_flowActive = false;
#ifdef Q_OS_ANDROID
    QPointer<FlowSizePreview> m_flowPreview;
    QPoint m_flowScreen;
#endif
};

#endif // __KISTOUCHGESTUREACTION_H_

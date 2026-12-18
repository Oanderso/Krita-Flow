/*
 * SPDX-FileCopyrightText: 2022 Sharaf Zaman <shzam@sdf.org>
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "KisTouchGestureAction.h"
#ifdef Q_OS_ANDROID
#include "FlowSizePreview.h"
#endif
#include <KisMainWindow.h>
#include <KisPart.h>
#include <QAction>
#include <QIcon>
#include <QTouchEvent>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_image_config.h>
#include "kis_input_manager.h"
#include <KisViewManager.h>
#include <kactioncollection.h>
#include <kis_debug.h>

KisTouchGestureAction::KisTouchGestureAction()
    : KisAbstractInputAction("Touch Gestures")
{
    setName(i18n("Touch Gestures"));
    setDescription(i18n("The Touch Gestures actions launch a single action for the specified gesture"));

    QHash<QString, int> shortcuts;
    shortcuts.insert(i18n("Undo"), UndoActionShortcut);
    shortcuts.insert(i18n("Redo"), RedoActionShortcut);
    shortcuts.insert(i18n("Toggle Canvas Only Mode"), ToggleCanvasOnlyShortcut);
    shortcuts.insert(i18n("Toggle Eraser"), ToggleEraserMode);
    shortcuts.insert(i18n("Toggle Eraser Preset"), ToggleEraserPreset);
    shortcuts.insert(i18n("Reset Display"), ResetDisplay);
    shortcuts.insert(i18n("Toggle Previous Brush Preset"), PreviousPresetShortcut);
    shortcuts.insert(i18n("Color Sampler"), ColorSampler);
    shortcuts.insert(i18n("Deselect"), Deselect);
    shortcuts.insert(i18n("Activate Next Layer"), NextLayer);
    shortcuts.insert(i18n("Activate Previous Layer"), PreviousLayer);
    shortcuts.insert(i18n("Activate Freehand Brush Tool"), FreehandBrush);
    shortcuts.insert(i18n("Freehand Selection Tool"), KisToolSelectContiguous);
    shortcuts.insert(i18n("Activate Move Tool"), KisToolMove);
    shortcuts.insert(i18n("Activate Transform Tool"), KisToolTransform);
    shortcuts.insert(i18n("Adjust brush opacity horizontally or size vertically"), FlowAdjustBrush);
    shortcuts.insert(i18n("Switch Flow and Classic"), FlowHideControls);
    setShortcutIndexes(shortcuts);
}

void KisTouchGestureAction::begin(int shortcut, QEvent *event)
{
#ifdef Q_OS_ANDROID
    if (m_flowPreview) m_flowPreview->finish(true);
#endif
    m_shortcut = shortcut;
    m_flowActive = false;
    if (shortcut != FlowAdjustBrush) return;

    auto *touch = dynamic_cast<QTouchEvent *>(event);
    auto *manager = inputManager();
    auto *view = manager && manager->canvas() ? manager->canvas()->viewManager() : nullptr;
    if (!touch || !view || touch->touchPoints().size() != 3 ||
        (touch->touchPointStates() & Qt::TouchPointReleased)) return;

    auto *resources = view->canvasResourceProvider();
    if (!resources) return;
    m_flowOrigin = QPointF();
    for (const auto &point : touch->touchPoints()) m_flowOrigin += point.pos();
    m_flowOrigin /= 3.0;
#ifdef Q_OS_ANDROID
    QPointF screen;
    for (const auto &point : touch->touchPoints()) screen+=point.screenPos();
    m_flowScreen=(screen/3.0).toPoint();
#endif
    m_flowGesture.begin(resources->size(), resources->opacity(), KisImageConfig(true).maxBrushSize());
    m_flowActive = true;
}

void KisTouchGestureAction::end(QEvent *event)
{
    if (m_shortcut == FlowAdjustBrush) {
        m_flowActive = false;
#ifdef Q_OS_ANDROID
        if (m_flowPreview) m_flowPreview->finish(!event || event->type()==QEvent::TouchCancel);
#endif
        return;
    }
    Q_UNUSED(event)

    QString actionName;
    switch (m_shortcut) {
    case UndoActionShortcut:
        actionName = QStringLiteral("edit_undo");
        break;
    case RedoActionShortcut:
        actionName = QStringLiteral("edit_redo");
        break;
    case ToggleCanvasOnlyShortcut:
        actionName = QStringLiteral("view_show_canvas_only");
        break;
    case ToggleEraserMode:
        actionName = QStringLiteral("erase_action");
        break;
    case ResetDisplay:
        actionName = QStringLiteral("reset_display");
        break;
    case PreviousPresetShortcut:
        actionName = QStringLiteral("previous_preset");
        break;
    case ColorSampler:
        actionName = QStringLiteral("KritaSelected/KisToolColorSampler");
        break;
    case Deselect:
        actionName = QStringLiteral("deselect");
        break;
    case NextLayer:
        actionName = QStringLiteral("activateNextLayer");
        break;
    case PreviousLayer:
        actionName = QStringLiteral("activatePreviousLayer");
        break;
    case FreehandBrush:
        actionName = QStringLiteral("KritaShape/KisToolBrush");
        break;
    case KisToolSelectContiguous:
        actionName = QStringLiteral("KisToolSelectOutline");
        break;
    case KisToolMove:
        actionName = QStringLiteral("KritaTransform/KisToolMove");
        break;
    case KisToolTransform:
        actionName = QStringLiteral("KisToolTransform");
        break;
    case FlowHideControls:
#ifdef Q_OS_ANDROID
        actionName = QStringLiteral("flow_swap_workspace");
#else
        actionName = QStringLiteral("view_show_canvas_only");
#endif
        break;
    case FlowAdjustBrush:
        break;
    case ToggleEraserPreset:
        actionName = QStringLiteral("eraser_preset_action");
        break;
    }

    if (actionName.isEmpty()) {
        qWarning("KisTouchGestureAction: Unhandled shortcut %d", m_shortcut);
    } else {
        auto *window = KisPart::instance()->currentMainwindow();
        if (!window) return;
#ifdef Q_OS_ANDROID
        if (m_shortcut == ToggleCanvasOnlyShortcut && window->property("flowProfileActive").toBool())
            actionName = QStringLiteral("flow_hide_controls");
#endif
        KisKActionCollection *actionCollection = window->actionCollection();
        QAction *action = actionCollection->action(actionName);
        if (action) {
            action->trigger();
        } else {
            qWarning("KisTouchGestureAction: unable to find action '%s' for shortcut %d",
                     qUtf8Printable(actionName),
                     m_shortcut);
        }
    }
}

int KisTouchGestureAction::priority() const
{
    return 6;
}

void KisTouchGestureAction::inputEvent(QEvent *event)
{
    if (!m_flowActive || m_shortcut != FlowAdjustBrush) return;
    auto *touch = dynamic_cast<QTouchEvent *>(event);
    if (!touch || touch->type() != QEvent::TouchUpdate || touch->touchPoints().size() != 3 ||
        (touch->touchPointStates() & (Qt::TouchPointPressed | Qt::TouchPointReleased))) return;
    auto *manager = inputManager();
    auto *view = manager && manager->canvas() ? manager->canvas()->viewManager() : nullptr;
    if (!view || !view->canvasResourceProvider()) return;

    QPointF centroid;
    for (const auto &point : touch->touchPoints()) centroid += point.pos();
    const QPointF delta = centroid / 3.0 - m_flowOrigin;
    auto *resources = view->canvasResourceProvider();
    switch (m_flowGesture.update(delta.x(), delta.y())) {
    case FlowBrushGesture::Axis::Size: {
        const qreal size = m_flowGesture.size(delta.y());
        resources->setSize(size);
#ifdef Q_OS_ANDROID
        auto *canvas=manager->canvas();
        auto *widget=canvas->canvasWidget();
        if (widget) {
            if (m_flowPreview && m_flowPreview->parentWidget()!=widget) {
                m_flowPreview->hide();
                m_flowPreview->deleteLater();
                m_flowPreview.clear();
            }
            if (!m_flowPreview) m_flowPreview=new FlowSizePreview(widget);
            m_flowPreview->display(canvas,resources,m_flowScreen);
        }
#else
        view->showFloatingMessage(i18n("Brush size: %1 px", QString::number(size, 'f', 1)), QIcon(), 750, KisFloatingMessage::Low);
#endif
        break;
    }
    case FlowBrushGesture::Axis::Opacity: {
        const qreal opacity = m_flowGesture.opacity(delta.x());
        resources->setOpacity(opacity);
        view->showFloatingMessage(i18n("Brush opacity: %1%", qRound(opacity * 100.0)), QIcon(), 750, KisFloatingMessage::Low);
        break;
    }
    case FlowBrushGesture::Axis::None:
        break;
    }
}

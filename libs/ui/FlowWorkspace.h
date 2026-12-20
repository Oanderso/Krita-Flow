// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "KisMainWindow.h"
#include "FlowMode.h"
#include "FlowBrushChips.h"
#include "FlowControls.h"
#include <KoCanvasResourcesIds.h>
#include "FlowReferences.h"
#include <QElapsedTimer>
#include <QApplication>
#include "dialogs/kis_dlg_preferences.h"
#include "canvas/kis_canvas2.h"
#include <KoToolManager.h>
#include <KoToolBase.h>
#include <QDialog>
#include <QDialogButtonBox>
#include <QScrollArea>
#include <QScroller>
#include <QToolBar>
#include <QMenuBar>
#include <QStatusBar>
#include <QMdiArea>
#include <QTabBar>
#include "KisViewManager.h"
#include "KisDocument.h"
#include "kis_canvas_resource_provider.h"
#include "kis_image_config.h"
#include "input/kis_input_profile_manager.h"
#include "input/kis_input_profile.h"
#include <KoColor.h>
#include <kactioncollection.h>
#include <klocalizedstring.h>
#include <QAction>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QDockWidget>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QSettings>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <cmath>

// All surfaces are siblings above the central widget. They never enter the
// saved QMainWindow dock layout or change the dimensions of the canvas.
class FlowWorkspace final : public QObject
{
    KisMainWindow *win;
    KisViewManager *manager;
    QAction *canvas;
    QFrame *left, *right, *rail, *panel;
    QWidget *shield;
    QFrame *paletteBar, *editBar;
    QToolButton *brushButton, *eraserButton, *fillButton;
    QHash<QToolButton*,QString> directTools;
    QPointF palettePosition;
    bool paletteMoved = false;
    QElapsedTimer penPress;
    QPointer<QToolButton> lastTool;
    QElapsedTimer toolTap;
    QToolButton *grip, *fileGrip, *toolGrip, *color;
    QSlider *sizeSlider, *opacitySlider;
    QLabel *sizeValue, *opacityValue;
    QVBoxLayout *body;
    QPointer<QDockWidget> owner;
    QPointer<QWidget> content;
    QPointer<QToolButton> selected;
    QPointF position, filePosition, toolPosition;
    bool toolMoved = false;
    bool leftVertical = false, rightVertical = false, railVertical = true;
    QElapsedTimer gripTap;
    QPointer<QToolButton> lastGrip;
    QPoint dragOffset, gripStart;
    bool dragging = false;
    bool hadDocument = false;
    FlowMode mode;
    FlowBrushChips brushChips;
    bool applying = false;
    bool compact = false;
    bool checkPending = false;
    unsigned transition = 0;
    QList<QPointer<QWidget>> hiddenTabs;
    double maximum = 1000;
    QTimer refresh;
    QTimer documentTimer;

    QFrame *surface()
    {
        auto *f = new QFrame(win);
        f->setObjectName("FlowSurface");
        f->setStyleSheet(QStringLiteral(
            "QFrame#FlowSurface { background:rgba(40,40,40,179); border:none; border-radius:14px; }"
            "QToolButton[flow=true] { color:#f0f5f6; background:rgba(255,255,255,12); border:1px solid #888; border-radius:8px; padding:3px; }"
            "QToolButton[flow=true]:checked,QToolButton[flow=true]:pressed { background:#666; border:1px solid white; }"
            "QLabel[flow=true] { color:#f0f5f6; background:transparent; }"));
        f->hide();
        return f;
    }

    QToolButton *button(QWidget *parent, const QString &title)
    {
        auto *b = new QToolButton(parent);
        b->setProperty("flow", true);
        b->setMinimumSize(46,46);
        b->setIconSize(QSize(25,25));
        b->setFocusPolicy(Qt::NoFocus);
        b->setAccessibleName(title);
        b->setToolTip(title);
        b->setText(title);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        return b;
    }

    QLabel *label(QWidget *parent, const QString &text)
    {
        auto *l = new QLabel(text,parent);
        l->setProperty("flow", true);
        l->setAlignment(Qt::AlignCenter);
        return l;
    }

    void closePanel()
    {
        brushChips.detach();
        panel->hide();
        shield->hide();
        if (selected) selected->setChecked(false);
        selected.clear();
        if (content && owner) {
            if (owner->objectName() == QStringLiteral("KisLayerBox"))
                QMetaObject::invokeMethod(owner.data(), "setFlowPanelVisible", Q_ARG(bool, false));
            body->removeWidget(content);
            owner->setWidget(content);
            content->show();
        } else if (content) {
            content->hide();
            content->deleteLater();
        }
        content.clear();
        owner.clear();
    }

    void keyboard()
    {
        auto *dialog = new QDialog(win);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(i18n("Keyboard Shortcuts"));
        auto *layout = new QVBoxLayout(dialog);
        auto *editor = new ShortcutSettingsTab(dialog, "FlowShortcuts");
        auto *scroll = new QScrollArea(dialog);
        scroll->setWidgetResizable(true);
        scroll->setWidget(editor);
        layout->addWidget(scroll);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        connect(dialog, &QDialog::accepted, editor, &ShortcutSettingsTab::saveChanges);
        connect(dialog, &QDialog::rejected, editor, &ShortcutSettingsTab::cancelChanges);
        dialog->resize(win->size().boundedTo(QSize(920,720)));
        dialog->open();
    }

    void reference()
    {
        if (!manager->canvasBase()) return;
        auto *tools = KoToolManager::instance();
        const QString id = QStringLiteral("ToolReferenceImages");
        auto *tool = tools->toolById(manager->canvasBase(), id);
        if (!tool) return;
        auto *visible = win->actionCollection()->action("view_toggle_reference_images");
        if (visible && !visible->isChecked()) visible->trigger();
        tools->switchToolRequested(id);
        QMetaObject::invokeMethod(tool, "addReferenceImage", Qt::QueuedConnection);
    }

    void selectPen(bool eraser)
    {
        if (!manager->document()) return;
        auto *a = win->actionCollection()->action(eraser ? "eraser_select_preset_action" : "brush_select_preset_action");
        if (a && a->isEnabled()) {
            win->setProperty("flowEraserSlot",eraser);
            a->trigger();
            manager->canvasResourceProvider()->setEraserMode(eraser);
        }
    }

    QWidget *grid(bool files)
    {
        auto *scroll = new QScrollArea(panel);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setStyleSheet("QScrollArea {background:transparent;}");
        auto *page = new QWidget;
        scroll->setWidget(page);
        page->setAutoFillBackground(false);
        QScroller::grabGesture(scroll->viewport(), QScroller::TouchGesture);
        auto *layout = new QGridLayout(page);
        layout->setContentsMargins(0,0,0,0);
        int n = 0;
        auto tile = [&](const QString &name) {
            auto *b = button(page,name);
            b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            b->setMinimumHeight(62);
            b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
            layout->addWidget(b,n/3,n%3);
            ++n;
            return b;
        };
        auto add = [&](const char *id, const QString &name) {
            auto *a = win->actionCollection()->action(QString::fromLatin1(id));
            if (!a) return;
            auto *b = tile(name);
            if (files) {
                const QMap<QString,FlowIcons::Symbol> symbols = {
                    {"file_new",FlowIcons::New},{"file_open",FlowIcons::Open},{"file_close",FlowIcons::Close},
                    {"file_save",FlowIcons::Save},{"file_save_as",FlowIcons::SaveAs},
                    {"import_layer_as_paint_layer",FlowIcons::Import},{"options_configure",FlowIcons::Settings},
                    {"flow_import_resources",FlowIcons::Brush},{"manage_bundles",FlowIcons::Layers},
                    {"flow_swap_workspace",FlowIcons::Classic}
                };
                b->setIcon(FlowIcons::icon(symbols.value(QString::fromLatin1(id),FlowIcons::Open)));
            } else b->setIcon(a->icon());
            b->setEnabled(a->isEnabled());
            connect(b,&QToolButton::clicked,a,[this,a] {
                closePanel();
                a->trigger();
            });
        };
        if (files) {
            add("file_new",i18n("New"));
            add("file_open",i18n("Open"));
            add("file_close",i18n("Close Artwork"));
            add("file_save",i18n("Save"));
            add("file_save_as",i18n("Save As"));
            add("import_layer_as_paint_layer",i18n("Import Layer"));
            auto *referenceTile = tile(i18n("Add Reference"));
            referenceTile->setIcon(FlowIcons::icon(FlowIcons::Reference));
            connect(referenceTile, &QToolButton::clicked, this, [this] {
                closePanel();
                reference();
            });
            add("options_configure",i18n("Settings"));
            auto *keyboardTile = tile(i18n("Keyboard"));
            keyboardTile->setIcon(FlowIcons::icon(FlowIcons::Keyboard));
            connect(keyboardTile, &QToolButton::clicked, this, [this] {
                closePanel();
                keyboard();
            });
            add("flow_import_resources",i18n("Import Brushes"));
            add("manage_bundles",i18n("Libraries"));
            add("flow_swap_workspace",i18n("Classic"));
        } else {
            connect(tile(i18n("Brush")), &QToolButton::clicked, this, [this] {
                closePanel();
                selectPen(false);
            });
            add("KritaFill/KisToolFill",i18n("Fill"));
            add("KritaFill/KisToolGradient",i18n("Gradient"));
            add("KritaSelected/KisToolColorSampler",i18n("Sample"));
            add("KritaTransform/KisToolMove",i18n("Move"));
            add("KisToolTransform",i18n("Transform"));
            add("KisToolSelectOutline",i18n("Lasso"));
            add("KisToolSelectRectangular",i18n("Select"));
            add("KisToolCrop",i18n("Crop"));
            add("KritaShape/KisToolLine",i18n("Line"));
            add("KritaShape/KisToolRectangle",i18n("Rectangle"));
            add("KritaShape/KisToolEllipse",i18n("Ellipse"));
            add("krita_filter_hsvadjustment",i18n("HSV"));
            add("krita_filter_perchannel",i18n("RGB Curves"));
            add("split_alpha_into_mask",i18n("Opacity from Alpha"));
            add("krita_filter_colortoalpha",i18n("Color to Alpha"));

        }
        scroll->setMinimumWidth(qMin(win->width()-44, page->sizeHint().width()));
        return scroll;
    }

    void editReference(KisReferenceImage *ref)
    {
        if (!FlowReferences::contains(manager,ref)) return;
        closePanel();
        auto *visible = win->actionCollection()->action("view_toggle_reference_images");
        if (visible && !visible->isChecked()) visible->trigger();
        FlowReferences::select(manager,ref);
        if (rail->isHidden()) { mode.bare = false; updateMode(); }
        editBar->show();
        place();
    }

    void openPanel(QToolButton *b, const QString &id)
    {
        const bool same = selected == b;
        closePanel();
        if (same) return;
        editBar->hide();
        if (id == "tools" || id == "files") {
            content = grid(id == "files");
        } else if (id == "references") {
            content = FlowReferences::list(panel,manager,
                [this](KisReferenceImage *ref) { editReference(ref); },
                [this] { closePanel(); }, [this] { reference(); });
        } else {
            owner = win->dockWidget(id);
            if (!owner || !owner->widget()) {
                const auto fallback = id=="PresetDocker" ? "show_brush_presets" : "show_tool_options";
                if (id=="PresetDocker" || id=="sharedtooldocker")
                    if (auto *a = win->actionCollection()->action(fallback)) a->trigger();
                b->setChecked(false);
                return;
            }
            content = owner->widget();
            content->setParent(panel);
        }
        selected = b;
        b->setChecked(true);
        body->addWidget(content);
        content->show();
        shield->show();
        panel->show();
        place();
        if (owner && id == QStringLiteral("PresetDocker")) {
            brushChips.attach(content.data(),body,[this] {
                closePanel();
                if (auto *action=win->actionCollection()->action("show_brush_editor"))
                    action->trigger();
            });
            place();
        }
        if (owner && id == QStringLiteral("KisLayerBox"))
            QMetaObject::invokeMethod(owner.data(), "setFlowPanelVisible", Q_ARG(bool, true));
    }

    void menu(QToolButton *b, const QString &id)
    {
        b->setCheckable(true);
        connect(b,&QToolButton::clicked,this,[this,b,id] {
            lastTool.clear();
            openPanel(b,id);
        });
    }

    void toolTapAction(QToolButton *b)
    {
        const bool twice = lastTool==b && toolTap.isValid() &&
                           toolTap.elapsed() <= qMax(500,QApplication::doubleClickInterval());
        lastTool = b;
        toolTap.start();
        editBar->hide();
        if (selected==b) { closePanel(); lastTool.clear(); return; }
        closePanel();
        if (b==fillButton) {
            KoToolManager::instance()->switchToolRequested("KritaFill/KisToolFill");
        } else {
            selectPen(b==eraserButton);
        }
        if (twice) {
            lastTool.clear();
            openPanel(b,b==fillButton ? "sharedtooldocker" : "PresetDocker");
        }
        syncBrush();
    }

    void orient(QWidget *bar, bool vertical)
    {
        auto *layout = qobject_cast<QBoxLayout*>(bar->layout());
        if (!layout) return;
        FlowControls::orient(layout,vertical,bar==rail);
        if (bar!=rail) bar->adjustSize();
    }

    void toggleOrientation(QToolButton *g)
    {
        if (g==fileGrip) { leftVertical=!leftVertical; orient(left,leftVertical); }
        else if (g==toolGrip) { rightVertical=!rightVertical; orient(right,rightVertical); }
        else { railVertical=!railVertical; orient(rail,railVertical); }
        place();
    }

    QRect travel(QWidget *bar) const
    {
        const int top = bar == rail && !rightVertical && !toolMoved ? right->geometry().bottom()+8 : 8;
        return QRect(0,top,qMax(0,win->width()-bar->width()),
                     qMax(0,win->height()-top-bar->height()-FlowControls::bottom));
    }

    void place()
    {
        if (rail->isHidden()) return;
        // Keep all tools reachable on narrow phones and after a rotation.
        auto *tools = right->layout();
        const int extent = (rightVertical ? win->height()-FlowControls::bottom : win->width())-16;
        const int count = tools->count();
        const int length = qBound(24,(extent-14-(count-1)*tools->spacing())/count,FlowControls::buttonSize);
        for (int i=0; i<count; ++i) {
            auto *item = static_cast<QToolButton*>(tools->itemAt(i)->widget());
            item->setFixedSize(rightVertical ? QSize(46,length) : QSize(length,46));
            const int iconSize = qMin(25,length-6);
            item->setIconSize(QSize(iconSize,iconSize));
        }
        left->adjustSize();
        right->adjustSize();
        paletteBar->adjustSize();
        const int paletteX = win->width()-paletteBar->width()-8;
        const bool wrap = !paletteMoved && paletteX < right->width()+12;
        const int rightEdge = paletteMoved || wrap ? win->width()-8 : paletteX-6;
        right->move(toolMoved ? FlowControls::restore(toolPosition,travel(right))
                              : QPoint(qMax(0,rightEdge-right->width()),8));
        paletteBar->move(paletteMoved ? FlowControls::restore(palettePosition,travel(paletteBar))
                                      : QPoint(paletteX,wrap ? right->geometry().bottom()+6 : 8));
        auto filePoint = FlowControls::restore(filePosition,travel(left));
        if (QRect(filePoint,left->size()).intersects(right->geometry().adjusted(-5,0,5,5)))
            filePoint.setY(right->geometry().bottom()+6);
        left->move(filePoint);
        const int top = travel(rail).y();
        if (railVertical)
            rail->resize(FlowControls::thickness,qMin(480,qMax(180,win->height()-top-FlowControls::bottom)));
        else
            rail->resize(qMin(480,qMax(180,win->width()-16)),FlowControls::thickness);
        auto railPoint = FlowControls::restore(position,travel(rail));
        if (QRect(railPoint,rail->size()).intersects(left->geometry())) {
            const int below = left->geometry().bottom()+7;
            if (below < top+80 && win->height()-below-FlowControls::bottom >= 180) {
                if (railVertical)
                    rail->resize(FlowControls::thickness,qMin(480,win->height()-below-FlowControls::bottom));
                else
                    rail->resize(qMin(480,win->width()-16),FlowControls::thickness);
                railPoint.setY(below);
            } else {
                railPoint.setX(left->geometry().right()+rail->width()+6 < win->width()
                    ? left->geometry().right()+6 : qMax(0,left->x()-rail->width()-6));
            }
        }
        rail->move(railPoint);
        rail->raise();
        if (!editBar->isHidden()) {
            editBar->adjustSize();
            editBar->move(qMax(0,(win->width()-editBar->width())/2),
                          qMax(0,win->height()-editBar->height()-FlowControls::bottom));
            editBar->raise();
        }
        paletteBar->raise();
        if (selected) {
            shield->setGeometry(win->rect());
            shield->raise();
            const bool files = selected->parentWidget()==left;
            const int w = qMin(win->width()-16,qMax(355,panel->minimumSizeHint().width()));
            const int space = win->height()-top-FlowControls::bottom;
            const int h = qMin(space,owner ? 540 : (files ? 300 : 440));
            const int x = files ? qBound(8,left->x(),win->width()-w-8) : win->width()-w-8;
            int y = top;
            if (files) {
                const int below = left->geometry().bottom()+6;
                if (below+h <= win->height()-FlowControls::bottom) y = below;
                else if (left->y()-h-6 >= top) y = left->y()-h-6;
            }
            panel->setGeometry(x,y,w,h);
            if (!panel->geometry().intersects(left->geometry())) left->raise();
            panel->raise();
            if (!panel->geometry().intersects(paletteBar->geometry())) paletteBar->raise();
        } else left->raise();
        right->raise();
    }

    void syncBrush()
    {
        if (!manager->document()) return;
        auto *r = manager->canvasResourceProvider();
        if (!r) return;
        const QString active = KoToolManager::instance()->activeToolId();
        const bool pen = active=="KritaShape/KisToolBrush";
        const bool erasing = win->property("flowEraserSlot").toBool();
        brushButton->setChecked(pen && !erasing);
        eraserButton->setChecked(pen && erasing);
        fillButton->setChecked(active=="KritaFill/KisToolFill");
        for (auto it=directTools.cbegin(); it!=directTools.cend(); ++it)
            it.key()->setChecked(active==it.value());
        if (active!="ToolReferenceImages") editBar->hide();
        double diameter = qBound(0.01,double(r->size()),maximum);
        int opacity = qRound(r->opacity()*100);
        if (!sizeSlider->isSliderDown())
            sizeSlider->setValue(qRound(1000*std::log(diameter/0.01)/std::log(maximum/0.01)));
        if (!opacitySlider->isSliderDown()) opacitySlider->setValue(opacity);
        sizeValue->setText(QString::number(diameter,'f',diameter < 10 ? 1 : 0)+" px");
        opacityValue->setText(QString::number(opacity)+"%");
        const QString swatch = r->fgColor().toQColor().name();
        if (color->property("swatch").toString()!=swatch) {
            color->setProperty("swatch",swatch);
            color->setStyleSheet(QStringLiteral("QToolButton[flow=true] {background:%1; border:3px solid white; border-radius:23px;}").arg(swatch));
        }
    }

    bool flowProfile() const
    {
        auto *p = KisInputProfileManager::instance()->currentProfile();
        return p && p->name()==QStringLiteral("Krita Flow");
    }

    bool standardControl(QWidget *w) const
    {
        // QMainWindow owns the dock tab bars. Hiding them directly makes its
        // layout show them again, scheduling another check indefinitely.
        // Hide the docks and let Qt manage their tabs. Only hide document tabs.
        if (w->parentWidget() == win)
            return qobject_cast<QDockWidget*>(w) || qobject_cast<QToolBar*>(w)
                || qobject_cast<QMenuBar*>(w) || qobject_cast<QStatusBar*>(w);
        return qobject_cast<QTabBar*>(w) && qobject_cast<QMdiArea*>(w->parentWidget());
    }

    void suppress(QWidget *w)
    {
        if (!standardControl(w)) return;
        w->installEventFilter(this);
        if (!w->isHidden()) {
            if (qobject_cast<QTabBar*>(w) && qobject_cast<QMdiArea*>(w->parentWidget())
                && !hiddenTabs.contains(QPointer<QWidget>(w))) hiddenTabs.append(QPointer<QWidget>(w));
            w->hide();
        }
    }

    void hideClassic()
    {
        for (auto *w : win->findChildren<QWidget*>(QString(),Qt::FindDirectChildrenOnly)) suppress(w);
        for (auto *area : win->findChildren<QMdiArea*>()) {
            area->installEventFilter(this);
            for (auto *tab : area->findChildren<QTabBar*>(QString(),Qt::FindDirectChildrenOnly)) suppress(tab);
        }
    }

    // Qt can finish restoring docks or create a new tab bar after Show.
    // Never let a queued check hide Classic after a subsequent swap.
    void scheduleCheck()
    {
        if (checkPending) return;
        checkPending = true;
        QTimer::singleShot(0,this,[this] {
            checkPending = false;
            if (compact && canvas->isChecked()) hideClassic();
        });
    }

    void updateMode()
    {
        closePanel();
        compact = manager->document() && flowProfile() && canvas->isChecked();
        if (compact) {
            hideClassic();
            scheduleCheck();
        } else {
            const auto tabs = hiddenTabs;
            hiddenTabs.clear();
            for (const auto &tab : tabs) if (tab) tab->show();
        }
        const bool show = compact && mode.showFlow();
        for (auto *f : {left,right,rail,paletteBar}) f->setVisible(show);
        win->setProperty("flowControlsActive",compact && mode.workspace==FlowMode::Flow);
        if (!show) editBar->hide();
        if (show) {
            maximum = qMax(1.0,double(KisImageConfig(true).maxBrushSize()));
            syncBrush();
            place();
        } else refresh.stop();
    }

    void applyMode(bool retry = true)
    {
        const unsigned request = ++transition;
        closePanel();
        // Release the outgoing UI before Qt restores the incoming layout.
        // Keep the Android surface painting while the GL canvas initializes.
        compact = false;
        for (auto *f : {left,right,rail,paletteBar}) f->hide();
        applying = true;
        canvas->setChecked(mode.canvasOnly());
        applying = false;
        // Native Android can reject a transition while a toolbar is expanded.
        if (canvas->isChecked() != mode.canvasOnly()) {
            const FlowMode target = mode;
            mode = {canvas->isChecked() ? FlowMode::Flow : FlowMode::Classic, false};
            if (retry && flowProfile() && manager->document()) {
                QTimer::singleShot(0,this,[this,request,target] {
                    if (request != transition || !flowProfile() || !manager->document()) return;
                    mode = target;
                    applyMode(false);
                });
            }
        }
        updateMode();
        win->update();
        QTimer::singleShot(0,this,[this,request] {
            if (request != transition || !manager->document()) return;
            if (auto *canvasWidget = manager->canvas()) canvasWidget->update();
        });
    }

    void documentChanged()
    {
        bool active = manager->document()!=nullptr;
        win->setProperty("flowProfileActive",flowProfile());
        if (active != hadDocument) {
            hadDocument = active;
            mode = {active ? FlowMode::Flow : FlowMode::Classic, false};
            if (flowProfile()) { applyMode(); return; }
        }
        updateMode();
    }

    bool eventFilter(QObject *obj,QEvent *e) override
    {
        if (compact && canvas->isChecked()) {
            // Only new controls and restored Classic widgets need a check.
            // Opening a Flow panel or showing a slider must not scan the window.
            if (e->type() == QEvent::ChildPolished) {
                auto *child = qobject_cast<QWidget*>(static_cast<QChildEvent*>(e)->child());
                if (child && (standardControl(child) || qobject_cast<QMdiArea*>(child)))
                    scheduleCheck();
            } else if (e->type() == QEvent::ShowToParent || e->type() == QEvent::Show) {
                auto *widget = qobject_cast<QWidget*>(obj);
                if (widget && (widget == win || standardControl(widget) || qobject_cast<QMdiArea*>(widget)))
                    scheduleCheck();
            }
        }
        if (obj==win && e->type()==QEvent::Resize) place();
        if (obj==win && (e->type()==QEvent::Close || e->type()==QEvent::Hide)) closePanel();
        if (obj==shield) {
            switch (e->type()) {
            case QEvent::TouchEnd:
            case QEvent::TouchCancel:
            case QEvent::TabletRelease:
            case QEvent::MouseButtonRelease:
                closePanel();
                e->accept();
                return true;
            case QEvent::TouchBegin:
            case QEvent::TouchUpdate:
            case QEvent::TabletPress:
            case QEvent::TabletMove:
            case QEvent::MouseButtonPress:
            case QEvent::MouseButtonDblClick:
            case QEvent::MouseMove:
            case QEvent::Wheel:
                e->accept();
                return true;
            default: break;
            }
        }
        if (obj==color) {
            if (e->type()==QEvent::MouseButtonPress) {
                dragOffset = static_cast<QMouseEvent*>(e)->globalPos()-paletteBar->mapToGlobal(QPoint());
                dragging = false;
            }
            if (e->type()==QEvent::MouseMove && color->isDown()) {
                auto *mouse = static_cast<QMouseEvent*>(e);
                const QPoint point = win->mapFromGlobal(mouse->globalPos()-dragOffset);
                if (!dragging && (point-paletteBar->pos()).manhattanLength()<QApplication::startDragDistance()) return true;
                dragging = true;
                paletteMoved = true;
                closePanel();
                palettePosition = FlowControls::normalized(point,travel(paletteBar));
                place();
                return true;
            }
            if (e->type()==QEvent::MouseButtonRelease && dragging) {
                dragging = false;
                color->setDown(false);
                QSettings().setValue("Flow/color",palettePosition);
                return true;
            }
        }
        if (obj==grip || obj==fileGrip || obj==toolGrip) {
            auto *handle = static_cast<QToolButton*>(obj);
            auto *bar = obj==grip ? rail : (obj==fileGrip ? left : right);
            auto &saved = obj==grip ? position : (obj==fileGrip ? filePosition : toolPosition);
            const QString key = obj==grip ? QStringLiteral("Flow/rail")
                              : (obj==fileGrip ? QStringLiteral("Flow/fileBar")
                                               : QStringLiteral("Flow/toolBar"));
            if (e->type()==QEvent::MouseButtonPress || e->type()==QEvent::MouseButtonDblClick) {
                closePanel();
                gripStart = static_cast<QMouseEvent*>(e)->globalPos();
                dragging = true;
                dragOffset = static_cast<QMouseEvent*>(e)->globalPos()-bar->mapToGlobal(QPoint());
                return true;
            }
            if (dragging && (e->type()==QEvent::MouseMove || e->type()==QEvent::MouseButtonRelease)) {
                const auto global = static_cast<QMouseEvent*>(e)->globalPos();
                const bool moved = (global-gripStart).manhattanLength() >= QApplication::startDragDistance();
                if (moved) {
                    lastGrip.clear();
                    toolMoved = toolMoved || obj==toolGrip;
                    saved = FlowControls::normalized(win->mapFromGlobal(global-dragOffset),travel(bar));
                    place();
                }
                if (e->type()==QEvent::MouseButtonRelease) {
                    dragging = false;
                    if (moved) QSettings().setValue(key,saved);
                    else if (lastGrip==handle && gripTap.isValid() &&
                             gripTap.elapsed()<=qMax(300,QApplication::doubleClickInterval())) {
                        lastGrip.clear();
                        toggleOrientation(handle);
                    } else {
                        lastGrip=handle;
                        gripTap.start();
                    }
                }
                return true;
            }
        }
        return false;
    }

public:
    explicit FlowWorkspace(KisMainWindow *w)
        : QObject(w), win(w), manager(w->viewManager()),
          canvas(w->actionCollection()->action("view_show_canvas_only"))
    {
        if (!canvas) return;
        left = surface();
        right = surface();
        paletteBar = surface();
        editBar = surface();
        paletteMoved = QSettings().contains("Flow/color");
        palettePosition = QSettings().value("Flow/color").toPointF();
        rail = surface();
        panel = surface();
        panel->setStyleSheet(panel->styleSheet() + QStringLiteral(
            "QFrame#FlowSurface {background:#282828;border:1px solid #aaa;}"));
        body = new QVBoxLayout(panel);
        shield = new QWidget(win);
        shield->hide();
        shield->setAttribute(Qt::WA_AcceptTouchEvents);
        shield->installEventFilter(this);
        auto bar = [](QWidget *parent) {
            auto *l = new QHBoxLayout(parent);
            l->setContentsMargins(7,7,7,7);
            l->setSpacing(3);
            return l;
        };
        auto *files = bar(left);
        auto *tools = bar(right);
        toolMoved = QSettings().contains("Flow/toolBar");
        toolPosition = QSettings().value("Flow/toolBar",QPointF(1.,0.)).toPointF();
        toolGrip = FlowControls::handle(right,i18n("Move tool bar"));
        toolGrip->installEventFilter(this);
        tools->addWidget(toolGrip);
        auto actionButton = [this](QHBoxLayout *l,const QString &id) {
            if (auto *a = win->actionCollection()->action(id)) {
                auto *b = button(l->parentWidget(),a->text());
                b->setDefaultAction(a);
                b->setToolButtonStyle(Qt::ToolButtonIconOnly);
                connect(b,&QToolButton::pressed,this,[this]{closePanel();});
                l->addWidget(b);
            }
        };
        filePosition = QSettings().value("Flow/fileBar",QPointF(0.015,0.)).toPointF();
        fileGrip = FlowControls::handle(left,i18n("Move file and history controls"));
        fileGrip->installEventFilter(this);
        files->addWidget(fileGrip);
        auto *file = button(left,i18n("File"));
        files->addWidget(file);
        menu(file,"files");
        actionButton(files,"edit_undo");
        actionButton(files,"edit_redo");
        auto top = [this,tools](FlowIcons::Symbol icon, const QString &name) {
            auto *b = button(right,name);
            b->setIcon(FlowIcons::icon(icon));
            b->setToolButtonStyle(Qt::ToolButtonIconOnly);
            b->setCheckable(true);
            tools->addWidget(b);
            return b;
        };
        brushButton = top(FlowIcons::Brush,i18n("Brush"));
        eraserButton = top(FlowIcons::Eraser,i18n("Eraser"));
        fillButton = top(FlowIcons::Fill,i18n("Fill Tool"));
        for (auto *b : {brushButton,eraserButton,fillButton})
            connect(b,&QToolButton::clicked,this,[this,b] { toolTapAction(b); });
        auto directTool = [this,&top](FlowIcons::Symbol symbol, const QString &name, const QString &id) {
            auto *item = top(symbol,name);
            directTools.insert(item,id);
            connect(item,&QToolButton::clicked,this,[this,id] {
                closePanel();
                lastTool.clear();
                editBar->hide();
                KoToolManager::instance()->switchToolRequested(id);
                syncBrush();
            });
        };
        directTool(FlowIcons::Gradient,i18n("Gradient"),QStringLiteral("KritaFill/KisToolGradient"));
        directTool(FlowIcons::Transform,i18n("Transform"),QStringLiteral("KisToolTransform"));
        directTool(FlowIcons::Lasso,i18n("Lasso"),QStringLiteral("KisToolSelectOutline"));
        directTool(FlowIcons::Move,i18n("Move"),QStringLiteral("KritaTransform/KisToolMove"));
        menu(top(FlowIcons::Tools,i18n("Tools")),"tools");
        menu(top(FlowIcons::Layers,i18n("Layers")),"KisLayerBox");
        menu(top(FlowIcons::References,i18n("References")),"references");

        auto *toggle = new QAction(i18n("Switch brush and eraser"),win);
        win->actionCollection()->addAction("flow_toggle_pen",toggle);
        connect(toggle,&QAction::triggered,this,[this] {
            // A single barrel press can arrive through Android and Qt.
            if (penPress.isValid() && penPress.elapsed()<150) return;
            penPress.start();
            lastTool.clear();
            closePanel();
            editBar->hide();
            selectPen(!win->property("flowEraserSlot").toBool());
            syncBrush();
        });

        auto *editing = bar(editBar);
        auto *trash = button(editBar,i18n("Delete"));
        trash->setIcon(FlowIcons::icon(FlowIcons::Trash));
        trash->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        editing->addWidget(trash);
        auto *done = button(editBar,i18n("Done"));
        done->setIcon(FlowIcons::icon(FlowIcons::Done));
        done->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        editing->addWidget(done);
        connect(done,&QToolButton::clicked,this,[this] {
            editBar->hide();
            selectPen(false);
        });
        connect(trash,&QToolButton::clicked,this,[this] {
            editBar->hide();
            auto current = FlowReferences::layer(manager);
            if (!current) return;
            const auto shapes = current->shapeManager()->selection()->selectedShapes();
            if (shapes.size()==1)
                FlowReferences::remove(manager,dynamic_cast<KisReferenceImage*>(shapes.first()));
        });
        auto *edit = new QAction(win);
        win->actionCollection()->addAction("flow_edit_reference",edit);
        connect(edit,&QAction::triggered,this,[this,edit] {
            const QPointF point = edit->data().toPointF();
            edit->setData(false);
            auto current = FlowReferences::layer(manager);
            auto *base = manager->canvasBase();
            auto *visible = win->actionCollection()->action("view_toggle_reference_images");
            if (!current || !base || (visible && !visible->isChecked())) return;
            auto pos = base->coordinatesConverter()->widgetToDocument(point);
            auto *ref = dynamic_cast<KisReferenceImage*>(current->shapeManager()->shapeAt(pos));
            if (ref && ref->isVisible() && ref->transparency()<1.) {
                edit->setData(true);
                if (edit->property("flowDoubleTap").toBool()) editReference(ref);
            }
        });

        color = button(paletteBar,i18n("Color Picker"));
        color->setText(QString());
        color->setFixedSize(46,46);
        color->installEventFilter(this);
        bar(paletteBar)->addWidget(color);
        menu(color,"ColorSelectorNg");

        auto *stack = new QVBoxLayout(rail);
        FlowControls::styleRail(rail);
        stack->setSpacing(3);
        grip = FlowControls::handle(rail,i18n("Move brush controls"));
        grip->installEventFilter(this);
        stack->addWidget(grip,0,Qt::AlignHCenter);
        auto slider = [&](const QString &name, QLabel *&value, int limit) {
            auto *caption = new QWidget(rail);
            auto *lines = new QVBoxLayout(caption);
            lines->setContentsMargins(0,0,0,0);
            lines->setSpacing(1);
            caption->setFixedSize(56,34);
            lines->addWidget(label(caption,name));
            value = label(caption,QString());
            lines->addWidget(value);
            stack->addWidget(caption);
            auto *s = new FlowControls::BrushSlider(Qt::Vertical,rail);
            s->setAccessibleName(name);
            s->setRange(0,limit);
            stack->addWidget(s,1,Qt::AlignHCenter);
            return s;
        };
        sizeSlider = slider(i18n("Size"),sizeValue,1000);
        opacitySlider = slider(i18n("Opacity"),opacityValue,100);
        for (auto *group : {left,right}) {
            for (auto *item : group->findChildren<QToolButton*>(QString(),Qt::FindDirectChildrenOnly))
                item->setFixedSize(FlowControls::buttonSize,FlowControls::buttonSize);
            orient(group,false);
        }
        orient(rail,true);
        auto bind = [this](QSlider *s) {
            connect(s,&QSlider::actionTriggered,this,[this,s](int) {
                if (!manager->document()) return;
                auto *r = manager->canvasResourceProvider();
                const int v = s->sliderPosition();
                if (s==sizeSlider) r->setSize(0.01*std::pow(maximum/0.01,v/1000.));
                else r->setOpacity(v/100.);
            });
        };
        bind(sizeSlider);
        bind(opacitySlider);
        position = QSettings().value("Flow/rail",QPointF(0.015,0.5)).toPointF();
        // Coalesce only changes that affect visible controls. No periodic idle wakeups.
        refresh.setSingleShot(true);
        refresh.setInterval(32);
        auto requestRefresh = [this] {
            if (rail->isVisible() && qApp->applicationState()==Qt::ApplicationActive && !refresh.isActive())
                refresh.start();
        };
        connect(&refresh,&QTimer::timeout,this,&FlowWorkspace::syncBrush);
        connect(manager->canvasResourceProvider()->resourceManager(),
                &KoCanvasResourceProvider::canvasResourceChanged,this,[requestRefresh](int key,const QVariant &) {
            if (key==KoCanvasResource::Size || key==KoCanvasResource::Opacity ||
                key==KoCanvasResource::ForegroundColor || key==KoCanvasResource::EraserMode ||
                key==KoCanvasResource::CurrentPaintOpPreset) requestRefresh();
        });
        connect(KoToolManager::instance(),&KoToolManager::changedTool,this,requestRefresh);
        for (auto *slider : {sizeSlider,opacitySlider})
            connect(slider,&QSlider::sliderReleased,this,requestRefresh);
        connect(qApp,&QGuiApplication::applicationStateChanged,this,[this,requestRefresh](Qt::ApplicationState state) {
            if (state==Qt::ApplicationActive) requestRefresh();
            else refresh.stop();
        });
        win->installEventFilter(this);
        auto *hide = new QAction(i18n("Toggle Flow controls"),win);
        win->actionCollection()->addAction("flow_hide_controls",hide);
        connect(hide,&QAction::triggered,this,[this] {
            if (!flowProfile()) {canvas->trigger(); return;}
            mode.toggleControls();
            applyMode();
        });
        auto *swap = new QAction(i18n("Switch Flow and Classic"),win);
        win->actionCollection()->addAction("flow_swap_workspace",swap);
        connect(swap,&QAction::triggered,this,[this] {
            if (!flowProfile()) {canvas->trigger(); return;}
            mode.swapWorkspace();
            applyMode();
        });
        connect(canvas,&QAction::toggled,this,[this](bool) {
            if (applying) return;
            ++transition;
            mode.setCanvasOnly(canvas->isChecked());
            updateMode();
        });
        win->setProperty("flowProfileActive",flowProfile());
        connect(manager,&KisViewManager::viewChanged,this,[this] {
            win->setProperty("flowProfileActive",flowProfile());
            editBar->hide();
            closePanel();
            documentTimer.start();
        });
        connect(KisInputProfileManager::instance(),&KisInputProfileManager::currentProfileChanged,
                this,[this] {
            if (!flowProfile()) win->setProperty("flowEraserSlot",false);
            if (manager->document()) {
                mode = {flowProfile() ? FlowMode::Flow : FlowMode::Classic, false};
                win->setProperty("flowProfileActive",flowProfile());
                applyMode();
            } else documentChanged();
        });
        documentTimer.setSingleShot(true);
        connect(&documentTimer,&QTimer::timeout,this,&FlowWorkspace::documentChanged);
        documentTimer.start();
    }
};

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "KisMainWindow.h"
#include "FlowMode.h"
#include "FlowControls.h"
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
    QToolButton *grip, *fileGrip, *color;
    QSlider *sizeSlider, *opacitySlider;
    QLabel *sizeValue, *opacityValue;
    QVBoxLayout *body;
    QPointer<QDockWidget> owner;
    QPointer<QWidget> content;
    QPointer<QToolButton> selected;
    QPointF position, filePosition;
    QPoint dragOffset;
    bool dragging = false;
    bool hadDocument = false;
    FlowMode mode;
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
            "QFrame#FlowSurface { background:#202a30; border:1px solid #48565c; border-radius:14px; }"
            "QToolButton[flow=true] { color:#f0f5f6; background:transparent; border:0; border-radius:9px; padding:3px; }"
            "QToolButton[flow=true]:checked,QToolButton[flow=true]:pressed { background:#326961; }"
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
        panel->hide();
        shield->hide();
        if (selected) selected->setChecked(false);
        selected.clear();
        if (content && owner) {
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
            b->setIcon(a->icon());
            b->setEnabled(a->isEnabled());
            connect(b,&QToolButton::clicked,a,[this,a] {
                closePanel();
                a->trigger();
            });
        };
        if (files) {
            add("file_new",i18n("New"));
            add("file_open",i18n("Open"));
            add("file_close",i18n("Close"));
            add("file_save",i18n("Save"));
            add("file_save_as",i18n("Save As"));
            add("import_layer_as_paint_layer",i18n("Import Layer"));
            connect(tile(i18n("Add Reference")), &QToolButton::clicked, this, [this] {
                closePanel();
                reference();
            });
            add("options_configure",i18n("Settings"));
            connect(tile(i18n("Keyboard")), &QToolButton::clicked, this, [this] {
                closePanel();
                keyboard();
            });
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
            add("ToolReferenceImages",i18n("References"));
        }
        scroll->setMinimumWidth(qMin(win->width()-44, page->sizeHint().width()));
        return scroll;
    }

    void menu(QToolButton *b, const QString &id)
    {
        b->setCheckable(true);
        connect(b,&QToolButton::clicked,this,[this,b,id] {
            bool same = selected == b;
            closePanel();
            if (same) return;
            if (id == "tools" || id == "files") {
                content = grid(id == "files");
            } else {
                if (id == "PresetDocker") {
                    KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
                }
                owner = win->dockWidget(id);
                if (!owner || !owner->widget()) {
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
        });
    }

    QRect travel(QWidget *bar) const
    {
        const int top = bar == rail ? right->geometry().bottom()+8 : 8;
        return QRect(0,top,qMax(0,win->width()-bar->width()),
                     qMax(0,win->height()-top-bar->height()-FlowControls::bottom));
    }

    void place()
    {
        if (rail->isHidden()) return;
        left->adjustSize();
        right->adjustSize();
        right->move(qMax(0,win->width()-right->width()-10),10);
        auto filePoint = FlowControls::restore(filePosition,travel(left));
        if (QRect(filePoint,left->size()).intersects(right->geometry().adjusted(-5,0,5,5)))
            filePoint.setY(right->geometry().bottom()+6);
        left->move(filePoint);
        const int top = right->geometry().bottom()+8;
        rail->resize(60,qMin(480,qMax(180,win->height()-top-FlowControls::bottom)));
        auto railPoint = FlowControls::restore(position,travel(rail));
        if (QRect(railPoint,rail->size()).intersects(left->geometry())) {
            const int below = left->geometry().bottom()+7;
            if (below < top+80 && win->height()-below-FlowControls::bottom >= 180) {
                rail->resize(60,qMin(480,win->height()-below-FlowControls::bottom));
                railPoint.setY(below);
            } else {
                railPoint.setX(left->geometry().right()+rail->width()+6 < win->width()
                    ? left->geometry().right()+6 : qMax(0,left->x()-rail->width()-6));
            }
        }
        rail->move(railPoint);
        rail->raise();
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
        } else left->raise();
        right->raise();
    }

    void syncBrush()
    {
        if (!manager->document()) return;
        auto *r = manager->canvasResourceProvider();
        if (!r) return;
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
        if (w->parentWidget() == win)
            return qobject_cast<QDockWidget*>(w) || qobject_cast<QToolBar*>(w)
                || qobject_cast<QMenuBar*>(w) || qobject_cast<QStatusBar*>(w)
                || qobject_cast<QTabBar*>(w);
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
        for (auto *f : {left,right,rail}) f->setVisible(show);
        if (show) {
            maximum = qMax(1.0,double(KisImageConfig(true).maxBrushSize()));
            syncBrush();
            refresh.start(125);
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
        for (auto *f : {left,right,rail}) f->hide();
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
            if (e->type()==QEvent::ChildPolished ||
                e->type()==QEvent::ShowToParent || e->type()==QEvent::Show) {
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
        if (obj==grip || obj==fileGrip) {
            auto *bar = obj==grip ? rail : left;
            auto &saved = obj==grip ? position : filePosition;
            if (e->type()==QEvent::MouseButtonPress) {
                closePanel();
                dragging = true;
                dragOffset = static_cast<QMouseEvent*>(e)->globalPos()-bar->mapToGlobal(QPoint());
                return true;
            }
            if (dragging && (e->type()==QEvent::MouseMove || e->type()==QEvent::MouseButtonRelease)) {
                QPoint p = win->mapFromGlobal(static_cast<QMouseEvent*>(e)->globalPos()-dragOffset);
                saved = FlowControls::normalized(p,travel(bar));
                place();
                if (e->type()==QEvent::MouseButtonRelease) {
                    dragging = false;
                    QSettings().setValue(obj==grip ? "Flow/rail" : "Flow/fileBar",saved);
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
        rail = surface();
        panel = surface();
        body = new QVBoxLayout(panel);
        shield = new QWidget(win);
        shield->hide();
        shield->setAttribute(Qt::WA_AcceptTouchEvents);
        shield->installEventFilter(this);
        auto bar = [](QWidget *parent) {
            auto *l = new QHBoxLayout(parent);
            l->setContentsMargins(5,5,5,5);
            l->setSpacing(3);
            return l;
        };
        auto *files = bar(left);
        auto *tools = bar(right);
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
        auto *brush = button(right,i18n("Presets"));
        tools->addWidget(brush);
        menu(brush,"PresetDocker");
        auto *toggle = new QAction(i18n("Switch brush and eraser"),win);
        win->actionCollection()->addAction("flow_toggle_pen",toggle);
        auto *eraser = button(right,i18n("Eraser"));
        eraser->setToolTip(i18n("Toggle brush and eraser. Use Presets to choose the active tip."));
        eraser->setCheckable(true);
        tools->addWidget(eraser);
        QPointer<QAction> preset = win->actionCollection()->action("eraser_preset_action");
        if (preset) {
            eraser->setChecked(preset->isChecked());
            connect(preset.data(),&QAction::toggled,eraser,&QToolButton::setChecked);
        }
        connect(toggle,&QAction::triggered,this,[this,preset] {
            closePanel();
            selectPen(preset ? !preset->isChecked() : !win->property("flowEraserSlot").toBool());
        });
        connect(eraser,&QToolButton::clicked,toggle,&QAction::trigger);
        auto *tool = button(right,i18n("Tools"));
        tools->addWidget(tool);
        menu(tool,"tools");
        auto *layers = button(right,i18n("Layers"));
        tools->addWidget(layers);
        menu(layers,"KisLayerBox");
        color = button(right,i18n("Color"));
        color->setText(QString());
        color->setFixedSize(46,46);
        tools->addWidget(color);
        menu(color,"ColorSelectorNg");

        auto *stack = new QVBoxLayout(rail);
        FlowControls::styleRail(rail);
        stack->setContentsMargins(2,2,2,16);
        stack->setSpacing(3);
        grip = FlowControls::handle(rail,i18n("Move brush controls"));
        grip->installEventFilter(this);
        stack->addWidget(grip,0,Qt::AlignHCenter);
        auto slider = [&](const QString &name, QLabel *&value, int limit) {
            stack->addWidget(label(rail,name));
            value = label(rail,QString());
            stack->addWidget(value);
            auto *s = new QSlider(Qt::Vertical,rail);
            s->setAccessibleName(name);
            s->setRange(0,limit);
            s->setFixedWidth(48);
            stack->addWidget(s,1,Qt::AlignHCenter);
            return s;
        };
        sizeSlider = slider(i18n("Size"),sizeValue,1000);
        opacitySlider = slider(i18n("Opacity"),opacityValue,100);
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
        connect(&refresh,&QTimer::timeout,this,&FlowWorkspace::syncBrush);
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

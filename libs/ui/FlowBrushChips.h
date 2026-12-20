// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "FlowBrushTap.h"
#include "widgets/kis_preset_chooser.h"
#include <KisResourceItemChooser.h>
#include <KisResourceItemListView.h>
#include <KisTagFilterResourceProxyModel.h>
#include <FlowBrushTags.h>
#include <QApplication>
#include <QKeyEvent>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QElapsedTimer>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QScrollBar>
#include <QScroller>
#include <QTabletEvent>
#include <QTimer>
#include <QTouchEvent>
#include <functional>

// Only attached while Flow borrows the native preset grid.
class FlowBrushChips final : public QObject, private FlowBrushPress
{
    QPointer<KisResourceItemListView> view;
    QPointer<KisTagFilterResourceProxyModel> model;
    QPointer<QLabel> ghost, marker;
    QPointer<KisPresetChooser> chooser;
    QPointer<QWidget> commands;
    QPointer<QPushButton> moveButton, tagButton, cancelButton;
    QSet<int> marked;
    bool consumingBack = false;
    QPersistentModelIndex source;
    QPoint origin, current;
    FlowBrushTap taps;
    QTimer hold, edge;
    QElapsedTimer clock;
    std::function<void()> edit;
    bool touchEnabled=false, scroller=false;
    QAbstractItemView::ScrollMode oldV{}, oldH{};
    enum Device { None, Mouse, Touch, Pen } device=None;
    State state=Waiting;

    void cancel() {
        hold.stop();
        edge.stop();
        if (ghost) ghost->hide();
        if (marker) marker->hide();
        device=None;
        source=QPersistentModelIndex();
        state=Waiting;
    }
    void updateSelection() {
        if (!view || !chooser || !commands) return;
        chooser->setMarkedPresets(marked);
        view->viewport()->update();
        tagButton->setVisible(!marked.isEmpty());
        tagButton->setText(i18n("Apply Tag (%1)",marked.size()));
        moveButton->setVisible(marked.isEmpty());
        moveButton->setText(moveButton->isChecked() ? i18n("Done Moving") : i18n("Move Brushes"));
        cancelButton->setVisible(!marked.isEmpty());
    }
    void clearSelection() {
        cancel();
        taps.reset();
        marked.clear();
        if (moveButton) moveButton->setChecked(false);
        updateSelection();
    }
    void toggleMark() {
        if (!source.isValid() || !view || !view->isVisible()) return;
        const int id = source.data(Qt::UserRole+KisAbstractResourceModel::Id).toInt();
        if (id<0) return;
        state = resolve(moveButton->isChecked(),false,true);
        if (state!=Marked) return;
        taps.reset();
        if (!marked.remove(id)) marked.insert(id);
        updateSelection();
    }
    void preview() {
        if (!view || !source.isValid() || !ghost || !marker) { cancel(); return; }
        ghost->move(current-QPoint(ghost->width()/2,ghost->height()/2+12));
        const auto at=view->indexAt(current);
        marker->setVisible(at.isValid() && at!=source);
        if (at.isValid()) marker->setGeometry(view->visualRect(at));
        ghost->raise();
    }
    void scrollEdge() {
        if (!view || state!=Moving) return;
        auto *vp=view->viewport();
        auto scroll=[](QScrollBar *bar,int p,int extent) {
            if (bar->maximum() && (p<24 || p>extent-24))
                bar->setValue(bar->value()+(p<24 ? -14 : 14));
        };
        scroll(view->verticalScrollBar(),current.y(),vp->height());
        scroll(view->horizontalScrollBar(),current.x(),vp->width());
        preview();
    }
    void beginMove() {
        if (!view || !model || !source.isValid() || !ghost || !view->isVisible()) { cancel(); return; }
        taps.reset();
        const auto rect=view->visualRect(source);
        ghost->setPixmap(view->viewport()->grab(rect));
        ghost->resize(rect.size());
        ghost->show();
        preview();
        edge.start(40);
    }
    bool input(Device kind, bool press, bool release, const QPoint &pos) {
        if (!view || !model) return false;
        if (device!=None && device!=kind) return true;
        if (press) {
            cancel();
            source=view->indexAt(pos);
            if (!source.isValid()) { taps.reset(); return false; }
            device=kind;
            origin=current=pos;
            if (!moveButton->isChecked()) hold.start(450);
            return true;
        }
        if (device==None) return false;
        if (!source.isValid()) { cancel(); taps.reset(); return true; }
        if (state==Waiting && (pos-origin).manhattanLength()>QApplication::startDragDistance()) {
            hold.stop();
            taps.reset();
            state=resolve(moveButton->isChecked(),true,false);
            if (state==Moving) beginMove();
        }
        if (state==Scrolling) {
            auto *v=view->verticalScrollBar();
            auto *h=view->horizontalScrollBar();
            v->setValue(v->value()+current.y()-pos.y());
            h->setValue(h->value()+current.x()-pos.x());
        }
        current=pos;
        if (!release) {
            if (state==Moving) preview();
            return true;
        }
        const QPersistentModelIndex start=source;
        const auto target=view->indexAt(pos);
        const State finished=state;
        cancel();
        if (finished==Moving) {
            if (target.isValid() && start!=target) model->moveFlowBrush(start,target);
        } else if (finished==Waiting && start==target && marked.isEmpty() && !moveButton->isChecked()) {
            const int id=start.data(Qt::UserRole+KisAbstractResourceModel::Id).toInt();
            const bool triple=taps.tap(id,clock.elapsed(),qMax(400,QApplication::doubleClickInterval()));
            if (view->currentIndex()!=start) view->setCurrentIndex(start);
            else Q_EMIT view->clicked(start);
            if (triple) QTimer::singleShot(0,this,[this] { if (view && edit) { auto fn=edit; fn(); } });
        } else taps.reset();
        return true;
    }
    bool eventFilter(QObject *obj,QEvent *event) override {
        const auto type=event->type();
        if (!view || !commands) return false;
        if ((type==QEvent::ShortcutOverride || type==QEvent::KeyPress || type==QEvent::KeyRelease)
                && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()
                && view->window()==QApplication::activeWindow()) {
            const auto key=static_cast<QKeyEvent*>(event)->key();
            if ((key==Qt::Key_Back || key==Qt::Key_Escape)
                    && (consumingBack || !marked.isEmpty() || moveButton->isChecked())) {
                if (type==QEvent::KeyPress) consumingBack=true;
                if (type==QEvent::KeyRelease) {
                    consumingBack=false;
                    clearSelection();
                }
                event->accept();
                return true;
            }
        }
        if (obj!=view->viewport()) return false;
        bool used=false;
        if (type==QEvent::Hide || type==QEvent::TouchCancel || type==QEvent::WindowDeactivate) {
            cancel(); taps.reset();
        } else if (type==QEvent::ContextMenu && device!=None) {
            used=true;
        } else if (type==QEvent::TouchBegin || type==QEvent::TouchUpdate || type==QEvent::TouchEnd) {
            auto *touch=static_cast<QTouchEvent*>(event);
            if (touch->touchPoints().size()!=1) { cancel(); taps.reset(); used=true; }
            else used=input(Touch,type==QEvent::TouchBegin,type==QEvent::TouchEnd,
                            touch->touchPoints().first().pos().toPoint());
        } else if (type==QEvent::TabletPress || type==QEvent::TabletMove || type==QEvent::TabletRelease) {
            auto *pen=static_cast<QTabletEvent*>(event);
            used=input(Pen,type==QEvent::TabletPress,type==QEvent::TabletRelease,pen->pos());
        } else if (type==QEvent::MouseButtonPress || type==QEvent::MouseButtonDblClick ||
                   type==QEvent::MouseMove || type==QEvent::MouseButtonRelease) {
            auto *mouse=static_cast<QMouseEvent*>(event);
            if (type==QEvent::MouseMove || mouse->button()==Qt::LeftButton)
                used=input(Mouse,type==QEvent::MouseButtonPress || type==QEvent::MouseButtonDblClick,
                           type==QEvent::MouseButtonRelease,mouse->pos());
        }
        if (used) event->accept();
        return used;
    }
public:
    FlowBrushChips() {
        clock.start();
        hold.setSingleShot(true);
        connect(&hold,&QTimer::timeout,this,&FlowBrushChips::toggleMark);
        connect(&edge,&QTimer::timeout,this,&FlowBrushChips::scrollEdge);
    }
    void attach(QWidget *panel,QVBoxLayout *body,std::function<void()> openEditor) {
        chooser=qobject_cast<KisPresetChooser*>(panel);
        if (!chooser) chooser=panel->findChild<KisPresetChooser*>();
        if (!chooser) return;
        auto *items=chooser->itemChooser();
        view=items->itemView();
        model=items->tagFilterModel();
        if (!view || !model) return;
        edit=std::move(openEditor);
        model->enableFlowBrushOrder(true);
        auto *vp=view->viewport();
        touchEnabled=vp->testAttribute(Qt::WA_AcceptTouchEvents);
        scroller=QScroller::hasScroller(vp);
        if (scroller) {
            QScroller::scroller(vp)->stop();
            QScroller::ungrabGesture(vp);
        }
        oldV=view->verticalScrollMode();
        oldH=view->horizontalScrollMode();
        view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        vp->setAttribute(Qt::WA_AcceptTouchEvents);
        commands=new QWidget(body->parentWidget());
        auto *row=new QHBoxLayout(commands);
        row->setContentsMargins(0,0,0,0);
        moveButton=new QPushButton(commands);
        moveButton->setCheckable(true);
        tagButton=new QPushButton(commands);
        cancelButton=new QPushButton(i18n("Cancel"),commands);
        for (auto *button : {moveButton.data(),tagButton.data(),cancelButton.data()}) {
            button->setMinimumHeight(44);
            row->addWidget(button);
        }
        body->insertWidget(0,commands);
        commands->show();
        connect(moveButton,&QPushButton::clicked,this,[this] {
            taps.reset();
            updateSelection();
        });
        connect(cancelButton,&QPushButton::clicked,this,&FlowBrushChips::clearSelection);
        connect(tagButton,&QPushButton::clicked,this,[this] {
            if (FlowBrushTags::apply(commands,{{ResourceType::PaintOpPresets,marked.values().toVector()}}))
                clearSelection();
        });
        updateSelection();
        qApp->installEventFilter(this);
        ghost=new QLabel(vp);
        marker=new QLabel(vp);
        for (auto *label : {ghost.data(),marker.data()}) {
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
            label->setStyleSheet(QStringLiteral("border: 3px solid #65e2c0; background: rgba(50,180,175,45);"));
            label->hide();
        }
    }
    void detach() {
        qApp->removeEventFilter(this);
        consumingBack=false;
        clearSelection();
        delete commands.data();
        chooser.clear();
        edit={};
        delete ghost.data();
        delete marker.data();
        if (view) {
            auto *vp=view->viewport();
            if (scroller) KisKineticScroller::createPreconfiguredScroller(view.data());
            vp->setAttribute(Qt::WA_AcceptTouchEvents,touchEnabled);
            view->setVerticalScrollMode(oldV);
            view->setHorizontalScrollMode(oldH);
        }
        if (model) model->enableFlowBrushOrder(false);
        model.clear();
        view.clear();
    }
};

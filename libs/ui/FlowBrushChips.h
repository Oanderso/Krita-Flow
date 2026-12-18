// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "FlowBrushTap.h"
#include "widgets/kis_preset_chooser.h"
#include <KisResourceItemChooser.h>
#include <KisResourceItemListView.h>
#include <KisTagFilterResourceProxyModel.h>
#include <QApplication>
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
class FlowBrushChips final : public QObject
{
    QPointer<KisResourceItemListView> view;
    QPointer<KisTagFilterResourceProxyModel> model;
    QPointer<QLabel> ghost, marker;
    QPersistentModelIndex source;
    QPoint origin, current;
    FlowBrushTap taps;
    QTimer hold, edge;
    QElapsedTimer clock;
    std::function<void()> edit;
    bool touchEnabled=false, scroller=false;
    QAbstractItemView::ScrollMode oldV{}, oldH{};
    enum Device { None, Mouse, Touch, Pen } device=None;
    enum State { Waiting, Scrolling, Moving } state=Waiting;

    void cancel() {
        hold.stop();
        edge.stop();
        if (ghost) ghost->hide();
        if (marker) marker->hide();
        device=None;
        source=QPersistentModelIndex();
        state=Waiting;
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
        state=Moving;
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
            hold.start(450);
            return true;
        }
        if (device==None) return false;
        if (!source.isValid()) { cancel(); taps.reset(); return true; }
        if (state==Waiting && (pos-origin).manhattanLength()>QApplication::startDragDistance()) {
            hold.stop();
            taps.reset();
            state=Scrolling;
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
        } else if (finished==Waiting && start==target) {
            const int id=start.data(Qt::UserRole+KisAbstractResourceModel::Id).toInt();
            const bool triple=taps.tap(id,clock.elapsed(),qMax(400,QApplication::doubleClickInterval()));
            if (view->currentIndex()!=start) view->setCurrentIndex(start);
            else Q_EMIT view->clicked(start);
            if (triple) QTimer::singleShot(0,this,[this] { if (view && edit) { auto fn=edit; fn(); } });
        } else taps.reset();
        return true;
    }
    bool eventFilter(QObject *,QEvent *event) override {
        const auto type=event->type();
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
        connect(&hold,&QTimer::timeout,this,&FlowBrushChips::beginMove);
        connect(&edge,&QTimer::timeout,this,&FlowBrushChips::scrollEdge);
    }
    void attach(QWidget *panel,std::function<void()> openEditor) {
        auto *chooser=panel->findChild<KisPresetChooser*>();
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
        vp->installEventFilter(this);
        ghost=new QLabel(vp);
        marker=new QLabel(vp);
        for (auto *label : {ghost.data(),marker.data()}) {
            label->setAttribute(Qt::WA_TransparentForMouseEvents);
            label->setStyleSheet(QStringLiteral("border: 3px solid #65e2c0; background: rgba(50,180,175,45);"));
            label->hide();
        }
    }
    void detach() {
        cancel();
        taps.reset();
        edit={};
        delete ghost.data();
        delete marker.data();
        if (view) {
            auto *vp=view->viewport();
            vp->removeEventFilter(this);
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

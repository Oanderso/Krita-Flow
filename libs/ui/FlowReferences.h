// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "KisReferenceImage.h"
#include "flake/KisReferenceImagesLayer.h"
#include "KisDocument.h"
#include "KisViewManager.h"
#include "canvas/kis_canvas2.h"
#include "canvas/kis_coordinates_converter.h"
#include "FlowIcons.h"
#include <KoSelection.h>
#include <KoShapeManager.h>
#include <KoToolManager.h>
#include <commands/KoShapeTransparencyCommand.h>
#include <QCheckBox>
#include <QFileInfo>
#include <QLabel>
#include <QScrollArea>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <klocalizedstring.h>

namespace FlowReferences {
class Visibility final : public KUndo2Command
{
    KisReferenceImage *image;
    bool visible;
    void apply(bool show) {
        image->update();
        image->setVisible(show);
        image->update();
    }
public:
    Visibility(KisReferenceImage *ref, bool show)
        : KUndo2Command(kundo2_i18n("Change reference visibility")), image(ref), visible(show) {}
    void redo() override { apply(visible); }
    void undo() override { apply(!visible); }
};

inline KisReferenceImagesLayerSP layer(KisViewManager *view)
{
    return view->document() ? view->document()->referenceImagesLayer() : KisReferenceImagesLayerSP();
}

inline bool contains(KisViewManager *view, KisReferenceImage *ref)
{
    auto current = layer(view);
    return current && current->referenceImages().contains(ref);
}

inline void select(KisViewManager *view, KisReferenceImage *ref)
{
    if (!contains(view,ref) || !ref->isVisible()) return;
    KoToolManager::instance()->switchToolRequested("ToolReferenceImages");
    auto *selection = layer(view)->shapeManager()->selection();
    selection->deselectAll();
    selection->select(ref);
    ref->update();
}

inline void remove(KisViewManager *view, KisReferenceImage *ref)
{
    if (!contains(view,ref)) return;
    auto current = layer(view);
    current->shapeManager()->selection()->deselectAll();
    view->canvasBase()->addCommand(current->removeReferenceImages(view->document(), {ref}));
}

template<class Edit, class Close, class Add>
QWidget *list(QWidget *parent, KisViewManager *view, Edit edit, Close close, Add add)
{
    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget;
    scroll->setWidget(page);
    auto *rows = new QVBoxLayout(page);
    auto *create = new QToolButton(page);
    create->setIcon(FlowIcons::icon(FlowIcons::Reference));
    create->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    create->setText(i18n("Add Reference"));
    create->setMinimumHeight(42);
    QObject::connect(create,&QToolButton::clicked,page,[add,close] { close(); add(); });
    rows->addWidget(create);
    auto current = layer(view);
    if (!current || current->referenceImages().isEmpty()) {
        rows->addWidget(new QLabel(i18n("No reference images"),page));
    } else {
        int n = 0;
        for (auto *ref : current->referenceImages()) {
            auto *line = new QHBoxLayout;
            auto *show = new QCheckBox(page);
            show->setChecked(ref->isVisible(false));
            show->setAccessibleName(i18n("Show reference"));
            auto *preview = new QToolButton(page);
            preview->setIconSize(QSize(44,44));
            preview->setIcon(QPixmap::fromImage(ref->getImage().scaled(88,88,Qt::KeepAspectRatio,Qt::SmoothTransformation)));
            preview->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            QString title = QFileInfo(ref->filename()).fileName();
            ++n;
            if (title.isEmpty()) title = i18n("Reference %1",n);
            preview->setText(preview->fontMetrics().elidedText(title,Qt::ElideMiddle,135));
            preview->setToolTip(title);
            preview->setEnabled(show->isChecked());
            auto *del = new QToolButton(page);
            del->setIcon(FlowIcons::icon(FlowIcons::Trash));
            del->setAccessibleName(i18n("Delete reference"));
            del->setMinimumSize(42,42);
            line->addWidget(show);
            line->addWidget(preview,1);
            line->addWidget(del);
            rows->addLayout(line);
            auto *controls = new QHBoxLayout;
            auto *slider = new QSlider(Qt::Horizontal,page);
            slider->setRange(0,100);
            slider->setMinimumHeight(38);
            slider->setValue(qRound((1-ref->transparency())*100));
            slider->setAccessibleName(i18n("Reference opacity"));
            controls->addWidget(new QLabel(i18n("Opacity"),page));
            controls->addWidget(slider,1);
            auto *amount = new QLabel(QString::number(slider->value())+"%",page);
            controls->addWidget(amount);
            rows->addLayout(controls);
            QObject::connect(slider,&QSlider::valueChanged,page,[view,ref,amount](int v) {
                if (!contains(view,ref)) return;
                amount->setText(QString::number(v)+"%");
                view->canvasBase()->addCommand(new KoShapeTransparencyCommand(ref,1.-v/100.));
            });
            QObject::connect(show,&QCheckBox::toggled,page,[view,ref,preview](bool on) {
                if (!contains(view,ref)) return;
                if (!on) layer(view)->shapeManager()->selection()->deselect(ref);
                preview->setEnabled(on);
                if (ref->isVisible(false)!=on)
                    view->canvasBase()->addCommand(new Visibility(ref,on));
            });
            QObject::connect(preview,&QToolButton::clicked,page,[edit,ref] { edit(ref); });
            QObject::connect(del,&QToolButton::clicked,page,[view,close,ref] { close(); remove(view,ref); });
        }
    }
    rows->addStretch();
    return scroll;
}
}

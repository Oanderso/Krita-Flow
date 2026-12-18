// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QWidget>
#include <brushengine/KisOptimizedBrushOutline.h>
#include <brushengine/kis_paint_information.h>
#include <brushengine/kis_paintop_preset.h>
#include <brushengine/kis_paintop_settings.h>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_coordinates_converter.h>

// Temporary canvas child. No stroke, layer or undo entry is created.
class FlowSizePreview final : public QWidget
{
    QTimer expiry;
    QPainterPath path;
    QPointF center;
    QString caption;
    bool reduced=false;
public:
    explicit FlowSizePreview(QWidget *canvas) : QWidget(canvas) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        expiry.setSingleShot(true);
        connect(&expiry,&QTimer::timeout,this,&QWidget::hide);
    }
    void finish(bool cancelled) {
        if (cancelled) hide();
        else if (isVisible()) expiry.start(300);
    }
    void display(KisCanvas2 *canvas,KisCanvasResourceProvider *resources,const QPoint &screenPoint) {
        auto *widget=canvas->canvasWidget();
        const auto *converter=canvas->coordinatesConverter();
        if (!widget || !converter) return;
        setGeometry(widget->rect());
        if (isHidden()) {
            // Keep the example still, on the side away from the initial contact.
            center=QPointF(width()*(widget->mapFromGlobal(screenPoint).x()<width()/2 ? .68 : .32),
                           height()*.46);
        }
        const qreal size=resources->size();
        const QPointF pixel=converter->widgetToImage(center);
        const auto transform=converter->imageToWidgetTransform();
        path=QPainterPath();
        auto preset=resources->currentPreset();
        if (preset && preset->settings()) {
            KisPaintInformation info(pixel,1.0);
            info.setCanvasMirroredH(converter->xAxisMirrored());
            info.setCanvasMirroredV(converter->yAxisMirrored());
            info.setCanvasRotation(converter->rotationAngle());
            info.setRandomSource(new KisRandomSource());
            info.setPerStrokeRandomSource(new KisPerStrokeRandomSource());
            KisDistanceInformation distance(pixel,0.0);
            auto registration=info.registerDistanceInformation(&distance);
            KisPaintOpSettings::OutlineMode mode;
            mode.isVisible=true;
            mode.forceFullSize=true;
            const auto outline=preset->settings()->brushOutline(info,mode,converter->effectivePhysicalZoom());
            for (const auto &polygon : outline) path.addPolygon(transform.map(polygon));
        }
        if (path.isEmpty()) {
            QPainterPath circle;
            circle.addEllipse(pixel,size/2,size/2);
            path=transform.map(circle);
        }
        const auto bounds=path.boundingRect();
        const qreal ratio=qMax(bounds.width()/qMax(1.0,width()*.55),bounds.height()/qMax(1.0,height()*.65));
        reduced=ratio>1.0;
        caption=QString::number(size,'f',1)+QStringLiteral(" px");
        if (reduced) caption+=QStringLiteral("  ·  ")+QString::number(qMax(1,qRound(100/ratio)))+QStringLiteral("%");
        show();
        raise();
        update();
        expiry.start(1400);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto outline=[&p](const QPainterPath &shape) {
            p.setPen(QPen(QColor(0,0,0,220),3.5));
            p.drawPath(shape);
            p.setPen(QPen(Qt::white,1.5));
            p.drawPath(shape);
        };
        outline(path);
        const auto bounds=path.boundingRect();
        qreal bottom=bounds.bottom();
        if (reduced) {
            // Preserve the true-scale outline and add a reduced sample for oversized tips.
            const qreal ratio=qMax(bounds.width()/qMax(1.0,width()*.55),bounds.height()/qMax(1.0,height()*.65));
            QTransform fit;
            fit.translate(center.x(),center.y());
            fit.scale(1/ratio,1/ratio);
            fit.translate(-bounds.center().x(),-bounds.center().y());
            auto sample=fit.map(path);
            outline(sample);
            bottom=sample.boundingRect().bottom();
        }
        QFont f=font();
        f.setBold(true);
        f.setPixelSize(16);
        p.setFont(f);
        const int w=p.fontMetrics().horizontalAdvance(caption)+24;
        QRect badge(qBound(0,qRound(center.x()-w/2.0),qMax(0,width()-w)),
                    qBound(0,qRound(bottom+14),qMax(0,height()-36)),w,32);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20,26,30,225));
        p.drawRoundedRect(badge,9,9);
        p.setPen(Qt::white);
        p.drawText(badge,Qt::AlignCenter,caption);
    }
};

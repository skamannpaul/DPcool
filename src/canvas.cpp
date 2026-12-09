#include "canvas.h"
#include "render.h"
#include <QPainter>
#include <QMouseEvent>
#include <QCursor>

namespace dp {
Canvas::Canvas() {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    setAntialiasing(true);
}
void Canvas::setStudio(Studio *s) {
    if (model == s)
        return;
    if (model)
        disconnect(model, nullptr, this, nullptr);
    model = s;
    if (model) {
        connect(model, &Studio::painted, this, [this] {
            if (mode == -1)
                update();
        });
        connect(model, &Studio::thumbnailsChanged, this, [this] {
            if (mode >= 0)
                cache();
        });
        connect(model, &QObject::destroyed, this, [this] { model = nullptr; });
    }
    cache();
    emit studioChanged();
}
void Canvas::setPreview(int i) {
    if (i == mode)
        return;
    mode = i;
    cache();
    emit previewChanged();
}
void Canvas::cache() {
    if (mode == -2)
        art = logo(128);
    else if (model && mode >= 0)
        art = model->thumb(mode);
    setAcceptedMouseButtons(mode == -1 ? Qt::LeftButton : Qt::NoButton);
    setAcceptHoverEvents(mode == -1);
    update();
}
QRectF Canvas::outline() const {
    if (!model || !model->selectionCanDrag())
        return {};
    const auto &page = model->draft();
    auto b = page.items.value(model->selected()).box;
    const double sx = width() / page.size().width(), sy = height() / page.size().height();
    return {b.x() * sx, b.y() * sy, b.width() * sx, b.height() * sy};
}
void Canvas::paint(QPainter *p) {
    if (!model || !width() || !height())
        return;
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (mode == -1 && width() > model->view().size().width()) {
        // Repaint the same layout at editor zoom so glyphs remain sharp.
        p->save();
        p->scale(width() / model->view().size().width(), height() / model->view().size().height());
        drawPage(*p, model->view(), model->readings(), model->trends(), model->imageTime());
        p->restore();
    } else
        p->drawImage(boundingRect(), mode == -1 ? model->image() : art);
    if (mode != -1 || model->locked())
        return;
    if (model->snapping() && drag) {
        p->setPen(QColor(175, 163, 255, 110));
        for (int x = 0; x < model->view().size().width(); x += 4)
            for (int y = 0; y < model->view().size().height(); y += 4)
                p->drawPoint(QPointF(x * width() / model->view().size().width(),
                                     y * height() / model->view().size().height()));
    }
    auto r = outline();
    if (r.isEmpty())
        return;
    const QColor accent("#b79aff");
    p->setPen(QPen(QColor("#302541"), 3));
    p->setBrush(Qt::NoBrush);
    p->drawRect(r);
    p->setPen(QPen(accent, 1.6));
    p->drawRect(r);
    p->setBrush(Qt::white);
    p->setPen(QPen(QColor("#9566ef"), 1.5));
    for (double x : {r.left(), r.center().x(), r.right()})
        for (double y : {r.top(), r.center().y(), r.bottom()})
            if (x != r.center().x() || y != r.center().y())
                p->drawRoundedRect(QRectF(x - 3.5, y - 3.5, 7, 7), 1, 1);
}
int Canvas::edgeAt(QPointF pos) const {
    auto r = outline();
    if (r.isEmpty() || !r.adjusted(-6, -6, 6, 6).contains(pos))
        return 0;
    int h = qAbs(pos.x() - r.left()) < 6 ? 1 : qAbs(pos.x() - r.right()) < 6 ? 2 : 0;
    int v = qAbs(pos.y() - r.top()) < 6 ? 4 : qAbs(pos.y() - r.bottom()) < 6 ? 8 : 0;
    return h | v;
}
void Canvas::hoverMoveEvent(QHoverEvent *e) {
    if (!model || model->locked()) {
        unsetCursor();
        return;
    }
    const int edge = edgeAt(e->position());
    if (edge == 5 || edge == 10)
        setCursor(Qt::SizeFDiagCursor);
    else if (edge == 6 || edge == 9)
        setCursor(Qt::SizeBDiagCursor);
    else if (edge & 3)
        setCursor(Qt::SizeHorCursor);
    else if (edge & 12)
        setCursor(Qt::SizeVerCursor);
    else if (outline().contains(e->position()))
        setCursor(Qt::SizeAllCursor);
    else
        unsetCursor();
}
void Canvas::mousePressEvent(QMouseEvent *e) {
    if (!model || model->locked() || mode != -1 || !width() || !height()) {
        e->ignore();
        return;
    }
    forceActiveFocus();
    origin = e->position();
    edges = edgeAt(origin);
    const auto &pg = model->draft();
    if (!edges) {
        QPoint pt(qFloor(origin.x() * pg.size().width() / width()),
                  qFloor(origin.y() * pg.size().height() / height()));
        int idx = int(pg.items.size()) - 1;
        while (idx >= 0 && (pg.items[idx].hidden || pg.items[idx].locked || !pg.items[idx].box.contains(pt)))
            --idx;
        model->select(idx);
    }
    if (!model->selectionCanDrag())
        return;
    initial = pg.items[model->selected()].box;
    model->beginDrag();
    drag = true;
    e->accept();
}
QRect Canvas::reshape(QRect b, QPoint d, int edge, QSize area, bool snap) {
    auto align = [=](int v) { return snap ? qRound(v / 4.) * 4 : v; };
    if (d.isNull())
        return b;
    if (!edge)
        return bounded({QPoint(align(b.x() + d.x()), align(b.y() + d.y())), b.size()}, area);
    int x = b.x(), y = b.y(), right = x + b.width(), bottom = y + b.height();
    if (edge & 1)
        x = qBound(0, align(x + d.x()), right - minW);
    if (edge & 2)
        right = qBound(x + minW, align(right + d.x()), area.width());
    if (edge & 4)
        y = qBound(0, align(y + d.y()), bottom - minH);
    if (edge & 8)
        bottom = qBound(y + minH, align(bottom + d.y()), area.height());
    return {x, y, right - x, bottom - y};
}
void Canvas::mouseMoveEvent(QMouseEvent *e) {
    if (!drag || !model)
        return;
    const auto area = model->draft().size();
    QPointF dp = e->position() - origin;
    QPoint delta(qRound(dp.x() * area.width() / width()), qRound(dp.y() * area.height() / height()));
    model->drag(reshape(initial, delta, edges, area, model->snapping()));
}
void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (drag && model) {
        mouseMoveEvent(e);
        drag = false;
        model->endDrag();
        update();
    }
}
void Canvas::mouseUngrabEvent() {
    if (drag && model)
        model->endDrag(true);
    drag = false;
    update();
}
void Canvas::keyPressEvent(QKeyEvent *e) {
    if (!model || model->locked()) {
        e->ignore();
        return;
    }
    if (e->key() == Qt::Key_Escape) {
        if (drag)
            mouseUngrabEvent();
        else
            model->select(-1);
        return;
    }
    if (drag)
        return;
    if (e->key() == Qt::Key_Delete) {
        model->action("remove");
        return;
    }
    if (model->selected() < 0) {
        e->ignore();
        return;
    }
    auto b = model->draft().items[model->selected()].box;
    int step = e->modifiers() & Qt::ShiftModifier ? 4 : 1;
    switch (e->key()) {
    case Qt::Key_Left:
        model->change("x", b.x() - step);
        break;
    case Qt::Key_Right:
        model->change("x", b.x() + step);
        break;
    case Qt::Key_Up:
        model->change("y", b.y() - step);
        break;
    case Qt::Key_Down:
        model->change("y", b.y() + step);
        break;
    default:
        e->ignore();
    }
}
} // namespace dp

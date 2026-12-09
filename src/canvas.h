#pragma once
#include "studio.h"
#include <QQuickPaintedItem>
namespace dp {
class Canvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(dp::Studio *studio READ studio WRITE setStudio NOTIFY studioChanged)
    Q_PROPERTY(int preview READ preview WRITE setPreview NOTIFY previewChanged)
  public:
    Canvas();
    void paint(QPainter *p) override;
    Studio *studio() const { return model; }
    void setStudio(Studio *s);
    int preview() const { return mode; }
    void setPreview(int i);
    static QRect reshape(QRect base, QPoint delta, int edges, QSize area, bool snap);
  signals:
    void studioChanged();
    void previewChanged();

  protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseUngrabEvent() override;
    void keyPressEvent(QKeyEvent *) override;
    void hoverMoveEvent(QHoverEvent *) override;

  private:
    int edgeAt(QPointF pos) const;
    QRectF outline() const;
    void cache();
    Studio *model = nullptr;
    int mode = -1, edges = 0;
    QRect initial;
    QPointF origin;
    QImage art;
    bool drag = false;
};
} // namespace dp

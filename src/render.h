#pragma once
#include "layout.h"
#include <QImage>
namespace dp {
bool paintGameCell(QPainter &, const Page &, const Piece &, const Page &, const Values &, const QDateTime &);
void drawPage(QPainter &, const Page &, const Values &, const History &, const QDateTime &now);
QImage render(const Page &page, const Values &values, const History &history,
              const QDateTime &now = QDateTime::currentDateTime());
QImage toPanel(const QImage &image, int rotation);
QImage logo(int side);
} // namespace dp

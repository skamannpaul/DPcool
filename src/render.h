#pragma once
#include "layout.h"
#include <QImage>
namespace dp {
bool paintGameCell(QPainter &, const Page &, const Piece &, const Page &, const Values &);
void drawPage(QPainter &, const Page &, const Values &, const History &);
QImage render(const Page &page, const Values &values, const History &history);
QImage toPanel(const QImage &image, int rotation);
QImage logo(int side);
} // namespace dp

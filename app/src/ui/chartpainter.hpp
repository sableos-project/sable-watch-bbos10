#ifndef SABLE_CHARTPAINTER_HPP
#define SABLE_CHARTPAINTER_HPP

#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>

// What a chart shows: one slot a day, oldest first.
struct ChartData {
  struct Bar {
    int low;  // 0 for a bar that stands on the axis
    int high;
    int dot;  // 0: none
  };
  struct Label {
    int at;  // the value of a tick, or the index of a day
    QString text;
  };

  ChartData() : top(1), goal(0) {}

  QList<Bar> bars;
  QList<Label> ticks;
  QList<Label> days;
  int top;   // the value at the upper edge of the plot
  int goal;  // a dashed line; 0: none
};

// Draws the bars and lines, without the text, on a card's background. The
// plot rectangle lies inside the image; unit is the size of a design unit in
// pixels, so that lines and corners look the same on every screen.
QImage paintChart(const ChartData& data, const QSize& size, const QRectF& plot, qreal unit);

#endif

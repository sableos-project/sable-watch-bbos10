#include "chartpainter.hpp"

#include <QPainter>
#include <QPainterPath>

namespace {
const QRgb kCard = 0xff1c1f24;
const QRgb kGrid = 0xff34383e;
const QRgb kTotalBar = 0xff3987e5;
const QRgb kRangeBar = 0xff256abf;
const QRgb kInk = 0xfffafafa;
}  // namespace

QImage paintChart(const ChartData& data, const QSize& size, const QRectF& plot, qreal unit) {
  QImage image(size, QImage::Format_RGB32);
  image.fill(kCard);
  QPainter painter(&image);

  const qreal line = qMax<qreal>(1.0, qRound(unit * 0.15));
  const qreal scale = plot.height() / data.top;

  for (int i = 0; i < data.ticks.size(); ++i) {
    const qreal y = qRound(plot.bottom() - data.ticks[i].at * scale);
    painter.fillRect(QRectF(plot.left(), y - line / 2, plot.width(), line), QColor(kGrid));
  }

  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  const qreal slot = plot.width() / qMax(1, data.bars.size());
  for (int i = 0; i < data.bars.size(); ++i) {
    const ChartData::Bar& bar = data.bars[i];
    if (bar.high <= 0) continue;
    const bool range = bar.low > 0;
    const qreal centre = plot.left() + slot * (i + 0.5);
    const qreal width = range ? qMin<qreal>(slot * 0.5, unit * 2.0) : qMin<qreal>(slot * 0.75, unit * 5.0);
    const qreal y = plot.bottom() - bar.high * scale;
    const qreal radius = qMin<qreal>(unit * 0.5, width / 2);
    if (range) {
      // Lowest and highest may be the same: still show something.
      const qreal span = (bar.high - bar.low) * scale;
      const qreal height = qMax<qreal>(span, width);
      painter.setBrush(QColor(kRangeBar));
      painter.drawRoundedRect(QRectF(centre - width / 2, y - (height - span) / 2, width, height), radius, radius);
    } else {
      // Rounded at the top, square where it stands on the axis.
      const QRectF rect(centre - width / 2, y, width, plot.bottom() - y);
      painter.save();
      painter.setClipRect(rect);
      painter.setBrush(QColor(kTotalBar));
      painter.drawRoundedRect(rect.adjusted(0, 0, 0, radius), radius, radius);
      painter.restore();
    }
    if (bar.dot > 0) {
      const qreal dot = qMin<qreal>(slot * 0.3, unit * 0.8);
      const qreal ring = qMax<qreal>(1.0, unit * 0.2);
      const QPointF at(centre, plot.bottom() - bar.dot * scale);
      painter.setBrush(QColor(kCard));
      painter.drawEllipse(at, dot + ring, dot + ring);
      painter.setBrush(QColor(kInk));
      painter.drawEllipse(at, dot, dot);
    }
  }

  if (data.goal > 0 && data.goal <= data.top) {
    const qreal y = plot.bottom() - data.goal * scale;
    painter.setRenderHint(QPainter::Antialiasing, false);
    for (qreal x = plot.left(); x < plot.right(); x += unit * 1.75) {
      painter.fillRect(QRectF(x, qRound(y - line / 2), qMin<qreal>(unit, plot.right() - x), qMax<qreal>(2.0, line)),
                       QColor(kInk));
    }
  }
  return image;
}

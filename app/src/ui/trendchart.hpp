#ifndef SABLE_TRENDCHART_HPP
#define SABLE_TRENDCHART_HPP

#include <QRectF>
#include <bb/cascades/CustomControl>

#include "chartpainter.hpp"

namespace bb {
namespace cascades {
class Container;
class ImageView;
}  // namespace cascades
}  // namespace bb

class HealthModel;

// A chart in QML: TrendChart { model: health; series: "steps" }.
// It is drawn for the width it gets, so it follows the screen and rotation.
class TrendChart : public bb::cascades::CustomControl {
  Q_OBJECT
  Q_PROPERTY(QObject* model READ model WRITE setModel NOTIFY modelChanged)
  Q_PROPERTY(QString series READ series WRITE setSeries NOTIFY seriesChanged)

 public:
  explicit TrendChart(bb::cascades::Container* parent = 0);

  QObject* model() const;
  void setModel(QObject* model);
  QString series() const { return m_series; }
  void setSeries(const QString& series);

 signals:
  void modelChanged();
  void seriesChanged();

 private slots:
  void onFrame(const QRectF& frame);
  void redraw();

 private:
  void addLabel(const QString& text, const QRectF& box, bool alignRight);

  HealthModel* m_model;
  QString m_series;
  bb::cascades::Container* m_canvas;
  bb::cascades::ImageView* m_image;
  int m_width;
};

#endif

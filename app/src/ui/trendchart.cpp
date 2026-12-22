#include "trendchart.hpp"

#include <bb/ImageData>
#include <bb/PixelFormat>
#include <bb/cascades/AbsoluteLayout>
#include <bb/cascades/AbsoluteLayoutProperties>
#include <bb/cascades/Color>
#include <bb/cascades/Container>
#include <bb/cascades/DockLayout>
#include <bb/cascades/Image>
#include <bb/cascades/ImageView>
#include <bb/cascades/Label>
#include <bb/cascades/LayoutUpdateHandler>
#include <bb/cascades/SystemDefaults>
#include <bb/cascades/UIConfig>

#include "healthmodel.hpp"

using namespace bb::cascades;

namespace {
// In design units, which the system scales to the density of the screen.
const float kPlotHeight = 27.0f;
const float kLabelHeight = 5.0f;
const float kAxisWidth = 8.0f;
}  // namespace

TrendChart::TrendChart(Container* parent)
    : CustomControl(parent),
      m_model(0),
      m_canvas(Container::create().layout(AbsoluteLayout::create())),
      m_image(ImageView::create()),
      m_width(0) {
  m_canvas->setHorizontalAlignment(HorizontalAlignment::Fill);
  // Half a label above the plot, for the uppermost tick, and a row below it.
  m_canvas->setPreferredHeight(ui()->du(kLabelHeight * 1.5f + kPlotHeight));
  m_canvas->add(m_image);
  setRoot(m_canvas);
  LayoutUpdateHandler::create(m_canvas).onLayoutFrameChanged(this, SLOT(onFrame(const QRectF&)));
}

QObject* TrendChart::model() const { return m_model; }

void TrendChart::setModel(QObject* model) {
  HealthModel* health = qobject_cast<HealthModel*>(model);
  if (health == m_model) return;
  if (m_model) disconnect(m_model, 0, this, 0);
  m_model = health;
  if (m_model) connect(m_model, SIGNAL(changed()), this, SLOT(redraw()));
  emit modelChanged();
  redraw();
}

void TrendChart::setSeries(const QString& series) {
  if (series == m_series) return;
  m_series = series;
  emit seriesChanged();
  redraw();
}

void TrendChart::onFrame(const QRectF& frame) {
  const int width = qRound(frame.width());
  if (width == m_width) return;
  m_width = width;
  redraw();
}

void TrendChart::redraw() {
  const float label = ui()->du(kLabelHeight);
  const float axis = ui()->du(kAxisWidth);
  if (!m_model || m_series.isEmpty() || m_width < 2 * axis) return;

  const ChartData data = m_series == "steps" ? m_model->stepsChart() : m_model->heartChart();
  const QRectF plot(axis, label / 2, m_width - axis, ui()->du(kPlotHeight));
  const QSize size(m_width, qRound(plot.bottom() + ui()->du(0.5f)));

  // Qt stores blue first, Cascades red first.
  const QImage image = paintChart(data, size, plot, ui()->du(1.0f)).rgbSwapped();
  m_image->setImage(Image(bb::ImageData::fromPixels(image.constBits(), bb::PixelFormat::RGBX, size.width(),
                                                    size.height(), image.bytesPerLine())));
  m_image->setPreferredSize(size.width(), size.height());

  while (m_canvas->count() > 1) {
    Control* old = m_canvas->at(1);
    m_canvas->remove(old);
    old->deleteLater();
  }
  for (int i = 0; i < data.ticks.size(); ++i) {
    const float y = plot.bottom() - plot.height() * data.ticks[i].at / data.top;
    addLabel(data.ticks[i].text, QRectF(0, y - label / 2, axis - ui()->du(1.0f), label), true);
  }
  const float slot = plot.width() / qMax(1, data.bars.size());
  // A week has a label under every day; a month has room between its labels.
  const float width = data.days.size() == data.bars.size() ? slot : slot * 5;
  for (int i = 0; i < data.days.size(); ++i) {
    const float centre = plot.left() + slot * (data.days[i].at + 0.5f);
    const float x = qBound<float>(plot.left(), centre - width / 2, m_width - width);
    addLabel(data.days[i].text, QRectF(x, plot.bottom(), width, label), false);
  }
}

void TrendChart::addLabel(const QString& text, const QRectF& box, bool alignRight) {
  Label* label = Label::create(text)
                     .horizontal(alignRight ? HorizontalAlignment::Right : HorizontalAlignment::Center)
                     .vertical(VerticalAlignment::Center);
  label->textStyle()->setBase(SystemDefaults::TextStyles::smallText());
  label->textStyle()->setColor(Color::fromARGB(0xffa6a6a6));
  m_canvas->add(Container::create()
                    .layout(DockLayout::create())
                    .layoutProperties(AbsoluteLayoutProperties::create().x(box.x()).y(box.y()))
                    .preferredSize(box.width(), box.height())
                    .add(label));
}

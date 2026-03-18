#include "svg_diagram_widget.hpp"

#include "workbench_support.hpp"

#include <QPainter>
#include <QPalette>

namespace knot3d::gui {
namespace {

QString retheme_svg_for_dark_workbench(QString content) {
  if (content.isEmpty()) {
    return content;
  }

  content.replace("#f7f2ea", "#131c27", Qt::CaseInsensitive);
  content.replace("#17313b", "#dce8f4", Qt::CaseInsensitive);
  return content;
}

}  // namespace

SvgDiagramWidget::SvgDiagramWidget(QWidget* parent) : QWidget(parent) {
  setMinimumSize(300, 300);
}

void SvgDiagramWidget::clear() {
  renderer_.load(QByteArray());
  update();
}

void SvgDiagramWidget::load_svg(const QString& path) {
  const QString content = read_file_or_empty(path.toStdString());
  if (!content.isEmpty()) {
    renderer_.load(retheme_svg_for_dark_workbench(content).toUtf8());
  } else {
    renderer_.load(path);
  }
  update();
}

void SvgDiagramWidget::paintEvent(QPaintEvent* event) {
  QWidget::paintEvent(event);

  QPainter painter(this);
  painter.fillRect(rect(), palette().color(QPalette::Window));
  if (!renderer_.isValid()) {
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(rect(), Qt::AlignCenter, "Diagram preview");
    return;
  }

  const QRect draw_rect = rect().adjusted(16, 16, -16, -16);
  renderer_.render(&painter, draw_rect);
}

}  // namespace knot3d::gui

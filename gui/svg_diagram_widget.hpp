#pragma once

#include <QSvgRenderer>
#include <QWidget>

class QPaintEvent;

namespace knot3d::gui {

class SvgDiagramWidget : public QWidget {
public:
  explicit SvgDiagramWidget(QWidget* parent = nullptr);

  void clear();
  void load_svg(const QString& path);

protected:
  void paintEvent(QPaintEvent* event) override;

private:
  QSvgRenderer renderer_;
};

}  // namespace knot3d::gui

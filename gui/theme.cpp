#include "theme.hpp"

#include <QApplication>
#include <QColor>

namespace knot3d::gui {
namespace {

QColor color(const char* hex) {
  return QColor(QString::fromLatin1(hex));
}

}  // namespace

WorkbenchTheme build_dark_workbench_theme() {
  WorkbenchTheme theme;

  const QColor window = color("#0f151d");
  const QColor panel = color("#141c25");
  const QColor panel_alt = color("#1b2430");
  const QColor text = color("#e6eef6");
  const QColor text_muted = color("#9fb0c2");
  const QColor accent = color("#2a84ff");
  const QColor accent_hover = color("#4697ff");
  const QColor disabled = color("#5b6877");

  theme.palette = QPalette();
  theme.palette.setColor(QPalette::Window, window);
  theme.palette.setColor(QPalette::WindowText, text);
  theme.palette.setColor(QPalette::Base, panel);
  theme.palette.setColor(QPalette::AlternateBase, panel_alt);
  theme.palette.setColor(QPalette::Text, text);
  theme.palette.setColor(QPalette::Button, panel_alt);
  theme.palette.setColor(QPalette::ButtonText, text);
  theme.palette.setColor(QPalette::BrightText, color("#f8fbff"));
  theme.palette.setColor(QPalette::Highlight, accent);
  theme.palette.setColor(QPalette::HighlightedText, color("#f8fbff"));
  theme.palette.setColor(QPalette::PlaceholderText, text_muted);
  theme.palette.setColor(QPalette::Link, accent_hover);
  theme.palette.setColor(QPalette::ToolTipBase, panel_alt);
  theme.palette.setColor(QPalette::ToolTipText, text);
  theme.palette.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
  theme.palette.setColor(QPalette::Disabled, QPalette::Text, disabled);
  theme.palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
  theme.palette.setColor(QPalette::Disabled, QPalette::Highlight, color("#334155"));

  theme.style_sheet =
      "QDockWidget { font-weight: 600; }"
      "QDockWidget::title {"
      "  background: #16202b;"
      "  color: #f4f7fb;"
      "  padding: 8px 12px;"
      "  border-bottom: 1px solid #253243; }"
      "QMenuBar, QMenu, QToolBar, QStatusBar {"
      "  background: #101924;"
      "  color: #e6eef6; }"
      "QMenuBar::item { padding: 6px 10px; }"
      "QMenuBar::item:selected, QMenu::item:selected {"
      "  background: #1f2d3d;"
      "  color: #f8fbff; }"
      "QToolBar { spacing: 6px; padding: 4px; border: none; }"
      "QToolButton {"
      "  background: transparent;"
      "  border-radius: 7px;"
      "  padding: 6px 10px; }"
      "QToolButton:hover { background: #1f2d3d; }"
      "QLabel { color: #d9e5f1; }"
      "QPlainTextEdit, QTextEdit, QTableWidget, QLineEdit, QComboBox, QDoubleSpinBox {"
      "  background: #141c25;"
      "  color: #ecf4ff;"
      "  border: 1px solid #2a3644;"
      "  border-radius: 8px;"
      "  selection-background-color: #2a84ff;"
      "  selection-color: #f8fbff; }"
      "QComboBox, QDoubleSpinBox { padding: 5px 8px; min-height: 30px; }"
      "QComboBox::drop-down { border: none; width: 24px; }"
      "QHeaderView::section {"
      "  background: #18212b;"
      "  color: #b8c8d8;"
      "  padding: 7px 8px;"
      "  border: none;"
      "  border-bottom: 1px solid #2a3644; }"
      "QTableCornerButton::section {"
      "  background: #18212b;"
      "  border: 1px solid #2a3644; }"
      "QPushButton {"
      "  background: #1f6feb;"
      "  color: #f8fbff;"
      "  border: 1px solid #2c7ffc;"
      "  border-radius: 8px;"
      "  padding: 8px 12px; }"
      "QPushButton:hover { background: #2a84ff; }"
      "QPushButton:pressed { background: #1a5dca; }"
      "QPushButton:disabled {"
      "  background: #253241;"
      "  color: #6f8092;"
      "  border-color: #253241; }"
      "QCheckBox { spacing: 6px; }"
      "QCheckBox::indicator {"
      "  width: 16px;"
      "  height: 16px;"
      "  border-radius: 4px;"
      "  border: 1px solid #48607a;"
      "  background: #141c25; }"
      "QCheckBox::indicator:checked {"
      "  background: #2a84ff;"
      "  border-color: #2a84ff; }"
      "QProgressBar {"
      "  min-width: 180px;"
      "  background: #141c25;"
      "  color: #dbe7f4;"
      "  border: 1px solid #2a3644;"
      "  border-radius: 7px;"
      "  text-align: center; }"
      "QProgressBar::chunk {"
      "  background: #2a84ff;"
      "  border-radius: 6px; }"
      "QStatusBar::item { border: none; }";

  return theme;
}

void apply_dark_workbench_theme(QApplication& app) {
  const WorkbenchTheme theme = build_dark_workbench_theme();
  app.setStyle("Fusion");
  app.setPalette(theme.palette);
  app.setStyleSheet(theme.style_sheet);
}

}  // namespace knot3d::gui

#pragma once

#include <QPalette>
#include <QString>

class QApplication;

namespace knot3d::gui {

inline constexpr const char* kDefaultLightingPresetName = "Darkroom";

struct WorkbenchTheme {
  QPalette palette;
  QString style_sheet;
};

[[nodiscard]] WorkbenchTheme build_dark_workbench_theme();
void apply_dark_workbench_theme(QApplication& app);

}  // namespace knot3d::gui

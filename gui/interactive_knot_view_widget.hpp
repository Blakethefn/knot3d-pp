#pragma once

#include "session_store.hpp"

#include "knot3d/config.hpp"

#include <nlohmann/json_fwd.hpp>

#include <QWidget>

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include <vtkSmartPointer.h>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QVTKOpenGLNativeWidget;
class QString;

class vtkActor;
class vtkAxesActor;
class vtkGenericOpenGLRenderWindow;
class vtkInteractorStyleTrackballCamera;
class vtkOrientationMarkerWidget;
class vtkRenderer;

namespace knot3d::gui {

class InteractiveKnotViewWidget : public QWidget {
public:
  explicit InteractiveKnotViewWidget(const knot3d::VizConfig& config, QWidget* parent = nullptr);

  void set_display_preferences_changed_handler(
      std::function<void(const knot3d::ViewportDisplayPreferences&)> handler);
  [[nodiscard]] knot3d::ViewportDisplayPreferences display_preferences() const;

  void clear();
  void load_scene_bundle(const nlohmann::json& bundle);
  void set_display_preferences(const knot3d::ViewportDisplayPreferences& preferences);
  void set_tube_radius(double radius, bool notify = true);
  void set_axes_visible(bool visible, bool notify = true);
  void set_lighting_preset(const QString& preset_name, bool notify = true);
  void highlight_crossing(const std::optional<int>& crossing_index);
  void reset_camera();

private:
  void render();
  void clear_scene_actors();
  [[nodiscard]] QString resolve_lighting_preset(const QString& requested_name) const;
  void initialize_orientation_marker();
  void update_orientation_marker_colors(const QString& preset_name);
  void notify_display_preferences_changed();
  void apply_lighting_preset();
  void rebuild_scene(bool reset_camera_view);

  double tube_radius_ {};
  int tube_sides_ {};
  bool show_axes_ {true};
  std::size_t strand_count_ {};
  std::optional<int> highlighted_crossing_;
  std::vector<std::array<double, 3>> centerline_;
  std::vector<std::array<double, 3>> crossing_positions_;
  std::function<void(const knot3d::ViewportDisplayPreferences&)> display_preferences_changed_;

  QComboBox* lighting_combo_ {};
  QDoubleSpinBox* thickness_spin_ {};
  QCheckBox* axes_checkbox_ {};
  QPushButton* reset_camera_button_ {};
  QLabel* scene_label_ {};
  QVTKOpenGLNativeWidget* vtk_widget_ {};

  vtkSmartPointer<vtkGenericOpenGLRenderWindow> render_window_;
  vtkSmartPointer<vtkRenderer> renderer_;
  vtkSmartPointer<vtkInteractorStyleTrackballCamera> interactor_style_;
  vtkSmartPointer<vtkAxesActor> orientation_axes_;
  vtkSmartPointer<vtkOrientationMarkerWidget> orientation_widget_;
  vtkSmartPointer<vtkActor> tube_actor_;
  vtkSmartPointer<vtkActor> markers_actor_;
  vtkSmartPointer<vtkActor> highlight_actor_;
};

}  // namespace knot3d::gui

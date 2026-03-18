#include "interactive_knot_view_widget.hpp"

#include "theme.hpp"

#include <nlohmann/json.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <QVTKOpenGLNativeWidget.h>

#include <vtkActor.h>
#include <vtkAxesActor.h>
#include <vtkCamera.h>
#include <vtkCaptionActor2D.h>
#include <vtkCellArray.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkInteractorStyleTrackballCamera.h>
#include <vtkNew.h>
#include <vtkOrientationMarkerWidget.h>
#include <vtkPoints.h>
#include <vtkPolyData.h>
#include <vtkPolyDataMapper.h>
#include <vtkProperty.h>
#include <vtkRenderer.h>
#include <vtkTextProperty.h>
#include <vtkTubeFilter.h>
#include <vtkVertexGlyphFilter.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace knot3d::gui {
namespace {

constexpr double kMinTubeRadius = 0.02;
constexpr double kMaxTubeRadius = 0.30;
constexpr double kDefaultCameraAzimuthDegrees = 35.0;
constexpr double kDefaultCameraElevationDegrees = 25.0;

struct LightingPreset {
  const char* name;
  const char* background;
  const char* top;
  const char* tube_color;
  const char* marker_color;
  const char* highlight_color;
  double ambient;
  double diffuse;
  double specular;
  double specular_power;
};

constexpr std::array<LightingPreset, 3> kLightingPresets {{
    {"Studio", "#f8fbff", "#dbe7f4", "#0f766e", "#f59e0b", "#dc2626", 0.28, 0.70, 0.42, 22.0},
    {"Blueprint", "#edf6ff", "#c9ddf7", "#115e59", "#f97316", "#b91c1c", 0.24, 0.66, 0.55, 28.0},
    {"Darkroom", "#0f172a", "#1d3557", "#14b8a6", "#fbbf24", "#f87171", 0.22, 0.62, 0.62, 34.0},
}};

QColor color_from_hex(const char* value) {
  return QColor(QString::fromLatin1(value));
}

std::array<double, 3> rgbf(const QColor& color) {
  return {color.redF(), color.greenF(), color.blueF()};
}

LightingPreset lighting_preset_for(const QString& name) {
  for (const auto& preset : kLightingPresets) {
    if (name == preset.name) {
      return preset;
    }
  }
  return kLightingPresets.front();
}

std::vector<std::array<double, 3>> parse_points_json(const nlohmann::json& value) {
  std::vector<std::array<double, 3>> points;
  if (!value.is_array()) {
    return points;
  }

  points.reserve(value.size());
  for (const auto& point : value) {
    if (!point.is_array() || point.size() != 3) {
      continue;
    }
    points.push_back({
        point.at(0).get<double>(),
        point.at(1).get<double>(),
        point.at(2).get<double>(),
    });
  }
  return points;
}

void expand_bounds(
    const std::vector<std::array<double, 3>>& points,
    std::array<double, 3>& min_bounds,
    std::array<double, 3>& max_bounds,
    bool& has_bounds) {
  for (const auto& point : points) {
    if (!has_bounds) {
      min_bounds = point;
      max_bounds = point;
      has_bounds = true;
      continue;
    }

    for (std::size_t axis = 0; axis < point.size(); ++axis) {
      min_bounds[axis] = std::min(min_bounds[axis], point[axis]);
      max_bounds[axis] = std::max(max_bounds[axis], point[axis]);
    }
  }
}

QColor readable_overlay_text_color(const QColor& background) {
  return background.lightnessF() < 0.5F ? QColor("#dbe7f4") : QColor("#17313b");
}

vtkSmartPointer<vtkPolyData> build_polyline_data(const std::vector<std::array<double, 3>>& points) {
  auto poly_data = vtkSmartPointer<vtkPolyData>::New();
  if (points.size() < 2) {
    return poly_data;
  }

  vtkNew<vtkPoints> vtk_points;
  vtk_points->SetNumberOfPoints(static_cast<vtkIdType>(points.size()));
  for (vtkIdType index = 0; index < static_cast<vtkIdType>(points.size()); ++index) {
    const auto& point = points[static_cast<std::size_t>(index)];
    vtk_points->SetPoint(index, point[0], point[1], point[2]);
  }

  vtkNew<vtkCellArray> lines;
  lines->InsertNextCell(static_cast<vtkIdType>(points.size()));
  for (vtkIdType index = 0; index < static_cast<vtkIdType>(points.size()); ++index) {
    lines->InsertCellPoint(index);
  }

  poly_data->SetPoints(vtk_points);
  poly_data->SetLines(lines);
  return poly_data;
}

vtkSmartPointer<vtkPolyData> build_points_data(const std::vector<std::array<double, 3>>& points) {
  auto poly_data = vtkSmartPointer<vtkPolyData>::New();
  if (points.empty()) {
    return poly_data;
  }

  vtkNew<vtkPoints> vtk_points;
  vtk_points->SetNumberOfPoints(static_cast<vtkIdType>(points.size()));
  for (vtkIdType index = 0; index < static_cast<vtkIdType>(points.size()); ++index) {
    const auto& point = points[static_cast<std::size_t>(index)];
    vtk_points->SetPoint(index, point[0], point[1], point[2]);
  }

  poly_data->SetPoints(vtk_points);
  return poly_data;
}

}  // namespace

InteractiveKnotViewWidget::InteractiveKnotViewWidget(const knot3d::VizConfig& config, QWidget* parent)
    : QWidget(parent),
      tube_radius_(config.tube_radius),
      tube_sides_(std::max(6, config.tube_sides)),
      show_axes_(true) {
  auto* header = new QWidget(this);
  auto* header_layout = new QHBoxLayout(header);
  header_layout->setContentsMargins(0, 0, 0, 0);
  header_layout->setSpacing(8);

  lighting_combo_ = new QComboBox(header);
  for (const auto& preset : kLightingPresets) {
    lighting_combo_->addItem(preset.name);
  }
  lighting_combo_->setCurrentText(QString::fromLatin1(kDefaultLightingPresetName));

  thickness_spin_ = new QDoubleSpinBox(header);
  thickness_spin_->setDecimals(3);
  thickness_spin_->setRange(kMinTubeRadius, kMaxTubeRadius);
  thickness_spin_->setSingleStep(0.01);
  thickness_spin_->setKeyboardTracking(false);
  thickness_spin_->setValue(tube_radius_);

  axes_checkbox_ = new QCheckBox("Axes", header);
  axes_checkbox_->setChecked(show_axes_);

  reset_camera_button_ = new QPushButton("Reset Camera", header);
  reset_camera_button_->setMinimumHeight(30);
  scene_label_ = new QLabel("No scene loaded.", header);

  header_layout->addWidget(new QLabel("Lighting", header));
  header_layout->addWidget(lighting_combo_);
  header_layout->addWidget(new QLabel("Thickness", header));
  header_layout->addWidget(thickness_spin_);
  header_layout->addWidget(axes_checkbox_);
  header_layout->addWidget(reset_camera_button_);
  header_layout->addStretch(1);
  header_layout->addWidget(scene_label_);

  vtk_widget_ = new QVTKOpenGLNativeWidget(this);
  vtk_widget_->setMinimumSize(360, 360);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(8);
  layout->addWidget(header);
  layout->addWidget(vtk_widget_, 1);

  render_window_ = vtkSmartPointer<vtkGenericOpenGLRenderWindow>::New();
  renderer_ = vtkSmartPointer<vtkRenderer>::New();
  interactor_style_ = vtkSmartPointer<vtkInteractorStyleTrackballCamera>::New();

  vtk_widget_->setRenderWindow(render_window_);
  render_window_->AddRenderer(renderer_);
  if (render_window_->GetInteractor() != nullptr) {
    render_window_->GetInteractor()->SetInteractorStyle(interactor_style_);
    initialize_orientation_marker();
  }
  renderer_->GradientBackgroundOn();

  connect(lighting_combo_, &QComboBox::currentIndexChanged, this, [this](int) {
    set_lighting_preset(lighting_combo_->currentText());
  });
  connect(thickness_spin_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
    set_tube_radius(value);
  });
  connect(axes_checkbox_, &QCheckBox::toggled, this, [this](bool checked) {
    set_axes_visible(checked);
  });
  connect(reset_camera_button_, &QPushButton::clicked, this, [this]() {
    reset_camera();
  });

  apply_lighting_preset();
  set_axes_visible(show_axes_, false);
}

void InteractiveKnotViewWidget::set_display_preferences_changed_handler(
    std::function<void(const knot3d::ViewportDisplayPreferences&)> handler) {
  display_preferences_changed_ = std::move(handler);
}

knot3d::ViewportDisplayPreferences InteractiveKnotViewWidget::display_preferences() const {
  return knot3d::ViewportDisplayPreferences {
      .tube_radius = tube_radius_,
      .show_axes = show_axes_,
      .lighting_preset = lighting_combo_ != nullptr
          ? lighting_combo_->currentText().toStdString()
          : std::string(kDefaultLightingPresetName),
  };
}

void InteractiveKnotViewWidget::clear() {
  centerline_.clear();
  crossing_positions_.clear();
  highlighted_crossing_.reset();
  strand_count_ = 0;
  clear_scene_actors();
  scene_label_->setText("No scene loaded.");
  render();
}

void InteractiveKnotViewWidget::load_scene_bundle(const nlohmann::json& bundle) {
  centerline_ = parse_points_json(bundle.value("centerline", nlohmann::json::array()));
  crossing_positions_ = parse_points_json(bundle.value("crossing_positions", nlohmann::json::array()));
  strand_count_ = bundle.value("strand_count", std::size_t {0});
  if (strand_count_ == 0 && bundle.contains("strand_segments") && bundle.at("strand_segments").is_array()) {
    strand_count_ = bundle.at("strand_segments").size();
  }
  rebuild_scene(true);
}

void InteractiveKnotViewWidget::set_display_preferences(const knot3d::ViewportDisplayPreferences& preferences) {
  set_lighting_preset(QString::fromStdString(preferences.lighting_preset), false);
  set_axes_visible(preferences.show_axes, false);
  set_tube_radius(preferences.tube_radius, false);
}

void InteractiveKnotViewWidget::set_tube_radius(double radius, bool notify) {
  const double clamped_radius = std::clamp(radius, kMinTubeRadius, kMaxTubeRadius);
  tube_radius_ = clamped_radius;
  if (thickness_spin_ != nullptr && thickness_spin_->value() != clamped_radius) {
    const QSignalBlocker blocker(thickness_spin_);
    thickness_spin_->setValue(clamped_radius);
  }
  rebuild_scene(false);
  if (notify) {
    notify_display_preferences_changed();
  }
}

void InteractiveKnotViewWidget::set_axes_visible(bool visible, bool notify) {
  show_axes_ = visible;
  if (axes_checkbox_ != nullptr && axes_checkbox_->isChecked() != visible) {
    const QSignalBlocker blocker(axes_checkbox_);
    axes_checkbox_->setChecked(visible);
  }
  if (orientation_widget_ != nullptr) {
    orientation_widget_->SetEnabled(visible ? 1 : 0);
    orientation_widget_->InteractiveOff();
  }
  render();
  if (notify) {
    notify_display_preferences_changed();
  }
}

void InteractiveKnotViewWidget::set_lighting_preset(const QString& preset_name, bool notify) {
  const QString resolved_name = resolve_lighting_preset(preset_name);
  if (lighting_combo_ != nullptr && lighting_combo_->currentText() != resolved_name) {
    const QSignalBlocker blocker(lighting_combo_);
    lighting_combo_->setCurrentText(resolved_name);
  }
  apply_lighting_preset();
  render();
  if (notify) {
    notify_display_preferences_changed();
  }
}

void InteractiveKnotViewWidget::highlight_crossing(const std::optional<int>& crossing_index) {
  highlighted_crossing_ = crossing_index;
  if (highlight_actor_ != nullptr) {
    renderer_->RemoveActor(highlight_actor_);
    highlight_actor_ = nullptr;
  }
  if (!highlighted_crossing_.has_value()) {
    render();
    return;
  }

  const int crossing_index_value = *highlighted_crossing_;
  if (crossing_index_value < 0 || static_cast<std::size_t>(crossing_index_value) >= crossing_positions_.size()) {
    render();
    return;
  }

  vtkNew<vtkVertexGlyphFilter> glyph_filter;
  glyph_filter->SetInputData(build_points_data({crossing_positions_[static_cast<std::size_t>(crossing_index_value)]}));
  glyph_filter->Update();

  vtkNew<vtkPolyDataMapper> mapper;
  mapper->SetInputConnection(glyph_filter->GetOutputPort());

  highlight_actor_ = vtkSmartPointer<vtkActor>::New();
  highlight_actor_->SetMapper(mapper);
  auto* property = highlight_actor_->GetProperty();
  const QColor color = color_from_hex(lighting_preset_for(lighting_combo_->currentText()).highlight_color);
  property->SetColor(color.redF(), color.greenF(), color.blueF());
  property->LightingOff();
  property->SetPointSize(20.0);
  property->RenderPointsAsSpheresOn();
  property->SetOpacity(0.95);
  renderer_->AddActor(highlight_actor_);
  render();
}

void InteractiveKnotViewWidget::reset_camera() {
  if (centerline_.empty()) {
    return;
  }

  std::array<double, 3> min_bounds {};
  std::array<double, 3> max_bounds {};
  bool has_bounds = false;
  expand_bounds(centerline_, min_bounds, max_bounds, has_bounds);
  expand_bounds(crossing_positions_, min_bounds, max_bounds, has_bounds);
  if (!has_bounds) {
    return;
  }

  const std::array<double, 3> center {
      0.5 * (min_bounds[0] + max_bounds[0]),
      0.5 * (min_bounds[1] + max_bounds[1]),
      0.5 * (min_bounds[2] + max_bounds[2]),
  };
  const std::array<double, 3> extents {
      max_bounds[0] - min_bounds[0],
      max_bounds[1] - min_bounds[1],
      max_bounds[2] - min_bounds[2],
  };
  const double radius = 0.5 * std::sqrt(
      extents[0] * extents[0] +
      extents[1] * extents[1] +
      extents[2] * extents[2]);

  vtkCamera* camera = renderer_->GetActiveCamera();
  const double azimuth_radians = kDefaultCameraAzimuthDegrees * std::numbers::pi_v<double> / 180.0;
  const double elevation_radians = kDefaultCameraElevationDegrees * std::numbers::pi_v<double> / 180.0;
  const std::array<double, 3> direction {
      std::cos(elevation_radians) * std::cos(azimuth_radians),
      std::cos(elevation_radians) * std::sin(azimuth_radians),
      std::sin(elevation_radians),
  };
  const double view_angle_radians = camera->GetViewAngle() * std::numbers::pi_v<double> / 180.0;
  const double camera_distance = std::max(
      radius > 0.0 ? (radius / std::tan(view_angle_radians * 0.5)) * 1.2 : 0.0,
      1.0);

  camera->SetFocalPoint(center[0], center[1], center[2]);
  camera->SetPosition(
      center[0] + direction[0] * camera_distance,
      center[1] + direction[1] * camera_distance,
      center[2] + direction[2] * camera_distance);
  camera->SetViewUp(0.0, 0.0, 1.0);
  camera->OrthogonalizeViewUp();
  renderer_->ResetCameraClippingRange();
  render();
}

void InteractiveKnotViewWidget::render() {
  if (render_window_ != nullptr) {
    render_window_->Render();
  }
}

void InteractiveKnotViewWidget::clear_scene_actors() {
  if (tube_actor_ != nullptr) {
    renderer_->RemoveActor(tube_actor_);
    tube_actor_ = nullptr;
  }
  if (markers_actor_ != nullptr) {
    renderer_->RemoveActor(markers_actor_);
    markers_actor_ = nullptr;
  }
  if (highlight_actor_ != nullptr) {
    renderer_->RemoveActor(highlight_actor_);
    highlight_actor_ = nullptr;
  }
}

QString InteractiveKnotViewWidget::resolve_lighting_preset(const QString& requested_name) const {
  if (lighting_combo_ != nullptr && lighting_combo_->findText(requested_name) >= 0) {
    return requested_name;
  }
  return QString::fromLatin1(kDefaultLightingPresetName);
}

void InteractiveKnotViewWidget::initialize_orientation_marker() {
  orientation_axes_ = vtkSmartPointer<vtkAxesActor>::New();
  orientation_axes_->SetTotalLength(0.85, 0.85, 0.85);
  orientation_axes_->SetShaftTypeToCylinder();
  orientation_axes_->SetCylinderRadius(0.05);
  orientation_axes_->SetConeRadius(0.42);
  orientation_axes_->SetSphereRadius(0.55);
  orientation_axes_->SetXAxisLabelText("X");
  orientation_axes_->SetYAxisLabelText("Y");
  orientation_axes_->SetZAxisLabelText("Z");

  orientation_widget_ = vtkSmartPointer<vtkOrientationMarkerWidget>::New();
  orientation_widget_->SetOrientationMarker(orientation_axes_);
  orientation_widget_->SetInteractor(render_window_->GetInteractor());
  orientation_widget_->SetDefaultRenderer(renderer_);
  orientation_widget_->SetCurrentRenderer(renderer_);
  orientation_widget_->SetViewport(0.02, 0.02, 0.18, 0.18);
  orientation_widget_->InteractiveOff();
}

void InteractiveKnotViewWidget::update_orientation_marker_colors(const QString& preset_name) {
  if (orientation_axes_ == nullptr) {
    return;
  }

  const auto set_axis_color = [](vtkProperty* shaft, vtkProperty* tip, const QColor& color) {
    shaft->SetColor(color.redF(), color.greenF(), color.blueF());
    tip->SetColor(color.redF(), color.greenF(), color.blueF());
  };

  set_axis_color(orientation_axes_->GetXAxisShaftProperty(), orientation_axes_->GetXAxisTipProperty(), QColor("#ef4444"));
  set_axis_color(orientation_axes_->GetYAxisShaftProperty(), orientation_axes_->GetYAxisTipProperty(), QColor("#22c55e"));
  set_axis_color(orientation_axes_->GetZAxisShaftProperty(), orientation_axes_->GetZAxisTipProperty(), QColor("#60a5fa"));

  const QColor label_color = readable_overlay_text_color(color_from_hex(lighting_preset_for(preset_name).background));
  const auto apply_caption_style = [&](vtkCaptionActor2D* caption, const char* label) {
    caption->SetCaption(label);
    caption->BorderOff();
    caption->LeaderOff();
    auto* text_property = caption->GetCaptionTextProperty();
    text_property->SetColor(label_color.redF(), label_color.greenF(), label_color.blueF());
    text_property->BoldOn();
    text_property->ItalicOff();
    text_property->ShadowOff();
  };

  apply_caption_style(orientation_axes_->GetXAxisCaptionActor2D(), "X");
  apply_caption_style(orientation_axes_->GetYAxisCaptionActor2D(), "Y");
  apply_caption_style(orientation_axes_->GetZAxisCaptionActor2D(), "Z");

  if (orientation_widget_ != nullptr) {
    orientation_widget_->SetOutlineColor(label_color.redF(), label_color.greenF(), label_color.blueF());
  }
}

void InteractiveKnotViewWidget::notify_display_preferences_changed() {
  if (display_preferences_changed_) {
    display_preferences_changed_(display_preferences());
  }
}

void InteractiveKnotViewWidget::apply_lighting_preset() {
  const LightingPreset preset = lighting_preset_for(lighting_combo_->currentText());
  const auto background = rgbf(color_from_hex(preset.background));
  const auto top = rgbf(color_from_hex(preset.top));
  renderer_->SetBackground(background[0], background[1], background[2]);
  renderer_->SetBackground2(top[0], top[1], top[2]);

  if (tube_actor_ != nullptr) {
    auto* property = tube_actor_->GetProperty();
    const QColor tube_color = color_from_hex(preset.tube_color);
    property->SetColor(tube_color.redF(), tube_color.greenF(), tube_color.blueF());
    property->SetAmbient(preset.ambient);
    property->SetDiffuse(preset.diffuse);
    property->SetSpecular(preset.specular);
    property->SetSpecularPower(preset.specular_power);
    property->SetInterpolationToPhong();
  }

  if (markers_actor_ != nullptr) {
    auto* property = markers_actor_->GetProperty();
    const QColor marker_color = color_from_hex(preset.marker_color);
    property->SetColor(marker_color.redF(), marker_color.greenF(), marker_color.blueF());
  }

  if (highlight_actor_ != nullptr) {
    auto* property = highlight_actor_->GetProperty();
    const QColor highlight_color = color_from_hex(preset.highlight_color);
    property->SetColor(highlight_color.redF(), highlight_color.greenF(), highlight_color.blueF());
  }

  update_orientation_marker_colors(lighting_combo_->currentText());
}

void InteractiveKnotViewWidget::rebuild_scene(bool reset_camera_view) {
  clear_scene_actors();

  const std::size_t sample_count = centerline_.empty() ? 0 : centerline_.size() - 1;
  scene_label_->setText(QString("%1 crossings | %2 strands | %3 samples")
                            .arg(static_cast<qulonglong>(crossing_positions_.size()))
                            .arg(static_cast<qulonglong>(strand_count_))
                            .arg(static_cast<qulonglong>(sample_count)));

  if (centerline_.size() < 2) {
    scene_label_->setText("No scene loaded.");
    render();
    return;
  }

  vtkNew<vtkTubeFilter> tube_filter;
  tube_filter->SetInputData(build_polyline_data(centerline_));
  tube_filter->SetRadius(tube_radius_);
  tube_filter->SetNumberOfSides(tube_sides_);
  tube_filter->SetCapping(true);
  tube_filter->Update();

  vtkNew<vtkPolyDataMapper> tube_mapper;
  tube_mapper->SetInputConnection(tube_filter->GetOutputPort());

  tube_actor_ = vtkSmartPointer<vtkActor>::New();
  tube_actor_->SetMapper(tube_mapper);
  renderer_->AddActor(tube_actor_);

  if (!crossing_positions_.empty()) {
    vtkNew<vtkVertexGlyphFilter> glyph_filter;
    glyph_filter->SetInputData(build_points_data(crossing_positions_));
    glyph_filter->Update();

    vtkNew<vtkPolyDataMapper> marker_mapper;
    marker_mapper->SetInputConnection(glyph_filter->GetOutputPort());

    markers_actor_ = vtkSmartPointer<vtkActor>::New();
    markers_actor_->SetMapper(marker_mapper);
    auto* property = markers_actor_->GetProperty();
    property->LightingOff();
    property->SetPointSize(12.0);
    property->RenderPointsAsSpheresOn();
    renderer_->AddActor(markers_actor_);
  }

  apply_lighting_preset();
  if (reset_camera_view) {
    reset_camera();
  } else {
    renderer_->ResetCameraClippingRange();
    render();
  }
  highlight_crossing(highlighted_crossing_);
}

}  // namespace knot3d::gui

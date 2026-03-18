#pragma once

#include "engine_facade.hpp"
#include "export_service.hpp"
#include "session_store.hpp"
#include "task_runner.hpp"

#include <nlohmann/json.hpp>

#include <QMainWindow>
#include <QString>

#include <optional>

class QAction;
class QComboBox;
class QDockWidget;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTextEdit;

namespace knot3d::gui {

class InteractiveKnotViewWidget;
class SvgDiagramWidget;

class MainWindow : public QMainWindow {
public:
  MainWindow();

private:
  void build_ui();
  void build_actions();
  void build_menus();
  void build_toolbar();
  void apply_theme();
  void sync_viewport_preferences(const knot3d::ViewportDisplayPreferences& preferences);
  void set_status(const QString& message);
  void append_log(const QString& level, const QString& message);
  void set_busy(bool busy, const QString& message);

  [[nodiscard]] std::string current_pd_text() const;
  [[nodiscard]] std::filesystem::path current_output_prefix() const;
  [[nodiscard]] knot3d::PDCode parse_current_pd_code() const;

  void validate_current();
  void analyze_current(bool include_unknotting, bool include_mesh_export);
  void apply_pipeline_result(const nlohmann::json& result);
  [[nodiscard]] QString format_analysis_summary(const nlohmann::json& result) const;
  void populate_crossing_table(int crossing_count, const nlohmann::json& unknotting);
  void preview_selected_crossing();
  void load_example(const QString& key);
  void open_pd_file();
  void export_analysis_json();
  [[nodiscard]] knot3d::SessionState build_session_state() const;
  void save_session();
  void open_session();
  void apply_session_state(const knot3d::SessionState& state);
  void show_about();
  void show_preferences();

  knot3d::PipelineConfig pipeline_config_ {};
  knot3d::EngineFacade facade_;
  knot3d::SessionStore session_store_;
  knot3d::ExportService export_service_;
  TaskRunner task_runner_;

  nlohmann::json last_validation_result_;
  nlohmann::json last_analysis_result_;
  nlohmann::json last_crossing_preview_;
  std::optional<int> selected_crossing_index_;
  QString selected_example_;

  InteractiveKnotViewWidget* knot_view_ {};
  SvgDiagramWidget* diagram_view_ {};
  QPlainTextEdit* pd_editor_ {};
  QLineEdit* output_prefix_edit_ {};
  QTextEdit* analysis_summary_ {};
  QTableWidget* crossing_table_ {};
  QTextEdit* crossing_detail_ {};
  QTextEdit* log_console_ {};
  QProgressBar* progress_bar_ {};
  QComboBox* example_picker_ {};
  QPushButton* validate_button_ {};
  QPushButton* analyze_button_ {};
  QPushButton* unknot_button_ {};
  QPushButton* export_button_ {};
  QDockWidget* left_dock_ {};
  QDockWidget* right_dock_ {};
  QDockWidget* bottom_dock_ {};

  QAction* open_pd_action_ {};
  QAction* open_session_action_ {};
  QAction* save_session_action_ {};
  QAction* export_analysis_action_ {};
  QAction* validate_action_ {};
  QAction* analyze_action_ {};
  QAction* unknot_action_ {};
  QAction* export_mesh_action_ {};
  QAction* about_action_ {};
  QAction* preferences_action_ {};
};

}  // namespace knot3d::gui

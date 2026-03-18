#include "main_window.hpp"

#include "interactive_knot_view_widget.hpp"
#include "svg_diagram_widget.hpp"
#include "theme.hpp"
#include "workbench_support.hpp"

#include "knot3d/pd_code.hpp"

#include <QAction>
#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextEdit>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

#include <sstream>

namespace knot3d::gui {

MainWindow::MainWindow()
    : QMainWindow(nullptr),
      facade_(pipeline_config_),
      export_service_(session_store_),
      task_runner_(
          this,
          [this](bool busy, const QString& message) { set_busy(busy, message); },
          [this](int percent, const QString& message) {
            if (progress_bar_ != nullptr) {
              progress_bar_->setValue(percent);
            }
            set_status(message);
          },
          [this](const QString& level, const QString& message) { append_log(level, message); }) {
  setWindowTitle("knot3d++ Workbench");
  resize(1500, 920);
  build_ui();
  build_actions();
  build_menus();
  build_toolbar();
  apply_theme();
  set_status("Ready");
  load_example("trefoil");
}

void MainWindow::build_ui() {
  auto* central_splitter = new QSplitter(Qt::Horizontal, this);
  knot_view_ = new InteractiveKnotViewWidget(pipeline_config_.viz, central_splitter);
  knot_view_->set_display_preferences_changed_handler([this](const knot3d::ViewportDisplayPreferences& preferences) {
    sync_viewport_preferences(preferences);
  });
  diagram_view_ = new SvgDiagramWidget(central_splitter);
  central_splitter->setStretchFactor(0, 3);
  central_splitter->setStretchFactor(1, 2);
  setCentralWidget(central_splitter);
  sync_viewport_preferences(knot_view_->display_preferences());

  auto* left_panel = new QWidget(this);
  auto* left_layout = new QVBoxLayout(left_panel);
  left_layout->setContentsMargins(10, 10, 10, 10);
  left_layout->setSpacing(10);

  example_picker_ = new QComboBox(left_panel);
  example_picker_->addItem("Trefoil", "trefoil");
  example_picker_->addItem("Figure-Eight", "figure_eight");
  example_picker_->addItem("Cinquefoil", "cinquefoil");
  example_picker_->addItem("Unknot", "unknot");
  left_layout->addWidget(new QLabel("Examples", left_panel));
  left_layout->addWidget(example_picker_);

  output_prefix_edit_ = new QLineEdit(QString::fromStdString(default_output_prefix().string()), left_panel);
  auto* output_form = new QFormLayout();
  output_form->addRow("Output Prefix", output_prefix_edit_);
  left_layout->addLayout(output_form);

  pd_editor_ = new QPlainTextEdit(left_panel);
  pd_editor_->setPlaceholderText("Paste a PD code or JSON payload here.");
  pd_editor_->setMinimumWidth(360);
  left_layout->addWidget(new QLabel("PD Editor", left_panel));
  left_layout->addWidget(pd_editor_, 1);

  auto* button_row = new QWidget(left_panel);
  auto* button_layout = new QVBoxLayout(button_row);
  button_layout->setContentsMargins(0, 0, 0, 0);
  button_layout->setSpacing(8);

  validate_button_ = new QPushButton("Validate", button_row);
  analyze_button_ = new QPushButton("Analyze", button_row);
  unknot_button_ = new QPushButton("Unknot Search", button_row);
  export_button_ = new QPushButton("Export Mesh", button_row);

  button_layout->addWidget(validate_button_);
  button_layout->addWidget(analyze_button_);
  button_layout->addWidget(unknot_button_);
  button_layout->addWidget(export_button_);
  left_layout->addWidget(button_row);

  auto* left_dock = new QDockWidget("Input", this);
  left_dock->setWidget(left_panel);
  addDockWidget(Qt::LeftDockWidgetArea, left_dock);
  left_dock_ = left_dock;

  auto* right_panel = new QWidget(this);
  auto* right_layout = new QVBoxLayout(right_panel);
  right_layout->setContentsMargins(10, 10, 10, 10);
  right_layout->setSpacing(10);

  analysis_summary_ = new QTextEdit(right_panel);
  analysis_summary_->setReadOnly(true);
  analysis_summary_->setMinimumHeight(210);
  right_layout->addWidget(new QLabel("Analysis Summary", right_panel));
  right_layout->addWidget(analysis_summary_);

  crossing_table_ = new QTableWidget(0, 4, right_panel);
  crossing_table_->setHorizontalHeaderLabels({"Crossing", "Candidate", "Unknot?", "Method"});
  crossing_table_->horizontalHeader()->setStretchLastSection(true);
  crossing_table_->verticalHeader()->setVisible(false);
  crossing_table_->setSelectionBehavior(QAbstractItemView::SelectRows);
  crossing_table_->setSelectionMode(QAbstractItemView::SingleSelection);
  right_layout->addWidget(new QLabel("Crossing Table", right_panel));
  right_layout->addWidget(crossing_table_, 1);

  crossing_detail_ = new QTextEdit(right_panel);
  crossing_detail_->setReadOnly(true);
  crossing_detail_->setMinimumHeight(180);
  right_layout->addWidget(new QLabel("Crossing Detail", right_panel));
  right_layout->addWidget(crossing_detail_);

  auto* right_dock = new QDockWidget("Analysis", this);
  right_dock->setWidget(right_panel);
  addDockWidget(Qt::RightDockWidgetArea, right_dock);
  right_dock_ = right_dock;

  log_console_ = new QTextEdit(this);
  log_console_->setReadOnly(true);
  auto* bottom_dock = new QDockWidget("Log Console", this);
  bottom_dock->setWidget(log_console_);
  addDockWidget(Qt::BottomDockWidgetArea, bottom_dock);
  bottom_dock_ = bottom_dock;

  progress_bar_ = new QProgressBar(this);
  progress_bar_->setRange(0, 100);
  progress_bar_->setValue(0);
  statusBar()->addPermanentWidget(progress_bar_, 1);

  connect(example_picker_, &QComboBox::currentIndexChanged, this, [this](int index) {
    if (index < 0) {
      return;
    }
    load_example(example_picker_->itemData(index).toString());
  });
  connect(validate_button_, &QPushButton::clicked, this, [this]() { validate_current(); });
  connect(analyze_button_, &QPushButton::clicked, this, [this]() { analyze_current(false, false); });
  connect(unknot_button_, &QPushButton::clicked, this, [this]() { analyze_current(true, false); });
  connect(export_button_, &QPushButton::clicked, this, [this]() { analyze_current(false, true); });
  connect(crossing_table_, &QTableWidget::itemSelectionChanged, this, [this]() { preview_selected_crossing(); });
}

void MainWindow::build_actions() {
  open_pd_action_ = new QAction("Open PD File", this);
  open_session_action_ = new QAction("Open Session", this);
  save_session_action_ = new QAction("Save Session", this);
  export_analysis_action_ = new QAction("Export Analysis JSON", this);
  validate_action_ = new QAction("Validate", this);
  analyze_action_ = new QAction("Analyze", this);
  unknot_action_ = new QAction("Unknot Search", this);
  export_mesh_action_ = new QAction("Export Mesh", this);
  about_action_ = new QAction("About", this);
  preferences_action_ = new QAction("Preferences", this);

  connect(open_pd_action_, &QAction::triggered, this, [this]() { open_pd_file(); });
  connect(open_session_action_, &QAction::triggered, this, [this]() { open_session(); });
  connect(save_session_action_, &QAction::triggered, this, [this]() { save_session(); });
  connect(export_analysis_action_, &QAction::triggered, this, [this]() { export_analysis_json(); });
  connect(validate_action_, &QAction::triggered, this, [this]() { validate_current(); });
  connect(analyze_action_, &QAction::triggered, this, [this]() { analyze_current(false, false); });
  connect(unknot_action_, &QAction::triggered, this, [this]() { analyze_current(true, false); });
  connect(export_mesh_action_, &QAction::triggered, this, [this]() { analyze_current(false, true); });
  connect(about_action_, &QAction::triggered, this, [this]() { show_about(); });
  connect(preferences_action_, &QAction::triggered, this, [this]() { show_preferences(); });
}

void MainWindow::build_menus() {
  auto* file_menu = menuBar()->addMenu("File");
  file_menu->addAction(open_pd_action_);
  file_menu->addAction(open_session_action_);
  file_menu->addAction(save_session_action_);
  file_menu->addSeparator();
  file_menu->addAction(export_analysis_action_);
  file_menu->addAction(export_mesh_action_);

  auto* run_menu = menuBar()->addMenu("Run");
  run_menu->addAction(validate_action_);
  run_menu->addAction(analyze_action_);
  run_menu->addAction(unknot_action_);
  run_menu->addAction(export_mesh_action_);

  auto* view_menu = menuBar()->addMenu("View");
  view_menu->addAction(left_dock_->toggleViewAction());
  view_menu->addAction(right_dock_->toggleViewAction());
  view_menu->addAction(bottom_dock_->toggleViewAction());

  auto* examples_menu = menuBar()->addMenu("Examples");
  for (int index = 0; index < example_picker_->count(); ++index) {
    const QString label = example_picker_->itemText(index);
    const QString key = example_picker_->itemData(index).toString();
    auto* action = examples_menu->addAction(label);
    connect(action, &QAction::triggered, this, [this, key]() { load_example(key); });
  }

  auto* help_menu = menuBar()->addMenu("Help");
  help_menu->addAction(preferences_action_);
  help_menu->addAction(about_action_);
}

void MainWindow::build_toolbar() {
  auto* toolbar = addToolBar("Run");
  toolbar->addAction(validate_action_);
  toolbar->addAction(analyze_action_);
  toolbar->addAction(unknot_action_);
  toolbar->addAction(export_mesh_action_);
}

void MainWindow::apply_theme() {
  if (auto* app = qobject_cast<QApplication*>(QApplication::instance())) {
    knot3d::gui::apply_dark_workbench_theme(*app);
  }
}

void MainWindow::sync_viewport_preferences(const knot3d::ViewportDisplayPreferences& preferences) {
  pipeline_config_.viz.tube_radius = preferences.tube_radius;
  facade_.set_viz_config(pipeline_config_.viz);
}

void MainWindow::set_status(const QString& message) {
  statusBar()->showMessage(message);
}

void MainWindow::append_log(const QString& level, const QString& message) {
  log_console_->append(QString("[%1] %2").arg(level.toUpper(), message));
}

void MainWindow::set_busy(bool busy, const QString& message) {
  validate_button_->setEnabled(!busy);
  analyze_button_->setEnabled(!busy);
  unknot_button_->setEnabled(!busy);
  export_button_->setEnabled(!busy);
  validate_action_->setEnabled(!busy);
  analyze_action_->setEnabled(!busy);
  unknot_action_->setEnabled(!busy);
  export_mesh_action_->setEnabled(!busy);
  progress_bar_->setValue(busy ? std::max(progress_bar_->value(), 5) : 0);
  set_status(message);
}

std::string MainWindow::current_pd_text() const {
  return pd_editor_->toPlainText().toStdString();
}

std::filesystem::path MainWindow::current_output_prefix() const {
  const QString text = output_prefix_edit_->text().trimmed();
  if (text.isEmpty()) {
    return default_output_prefix();
  }
  return std::filesystem::path(text.toStdString());
}

knot3d::PDCode MainWindow::parse_current_pd_code() const {
  return knot3d::parse_pd_input(current_pd_text(), pipeline_config_.pd);
}

void MainWindow::validate_current() {
  const std::string raw_text = current_pd_text();
  task_runner_.run(
      "Validating PD",
      [this, raw_text](const knot3d::ProgressCallback&) {
        return facade_.validate_pd(raw_text);
      },
      [this](const knot3d::ValidationResult& validation) {
        last_validation_result_ = nlohmann::json(validation);
        last_analysis_result_ = nlohmann::json();
        analysis_summary_->setPlainText(QString::fromStdString(nlohmann::json(validation).dump(2)));
        populate_crossing_table(validation.crossing_count, nlohmann::json());
        crossing_detail_->setPlainText("Validation succeeded.\nNormalized PD is ready for analysis.");
        append_log("info", QString::fromStdString(validation.message));
      });
}

void MainWindow::analyze_current(bool include_unknotting, bool include_mesh_export) {
  const std::string raw_text = current_pd_text();
  const std::filesystem::path output_prefix = current_output_prefix();
  const QString title = include_unknotting
      ? "Running unknotting search"
      : (include_mesh_export ? "Exporting mesh bundle" : "Running analysis");

  task_runner_.run(
      title,
      [this, raw_text, output_prefix, include_unknotting, include_mesh_export](const knot3d::ProgressCallback& progress) {
        const knot3d::PDCode pd_code = knot3d::parse_pd_input(raw_text, pipeline_config_.pd);
        return facade_.run_pipeline(pd_code, output_prefix, include_unknotting, include_mesh_export, progress);
      },
      [this](const nlohmann::json& result) {
        apply_pipeline_result(result);
      });
}

void MainWindow::apply_pipeline_result(const nlohmann::json& result) {
  last_analysis_result_ = result;
  if (result.contains("analysis")) {
    analysis_summary_->setPlainText(format_analysis_summary(result));
  }
  if (result.contains("diagram_path") && result.at("diagram_path").is_string()) {
    diagram_view_->load_svg(QString::fromStdString(result.at("diagram_path").get<std::string>()));
  } else {
    diagram_view_->clear();
  }
  if (result.contains("centerline")) {
    knot_view_->load_scene_bundle(result);
    knot_view_->highlight_crossing(std::nullopt);
  } else {
    knot_view_->clear();
  }

  const int crossing_count = result.at("analysis").at("invariants").at("crossing_number").get<int>();
  const nlohmann::json unknotting = result.value("unknotting", nlohmann::json(nullptr));
  populate_crossing_table(crossing_count, unknotting);
  crossing_detail_->setPlainText("Select a crossing row to preview a single crossing change.");

  append_log("info", "Pipeline result refreshed.");
  if (result.contains("mesh_outputs") && !result.at("mesh_outputs").is_null()) {
    append_log("info", "Mesh bundle exported.");
  }
}

QString MainWindow::format_analysis_summary(const nlohmann::json& result) const {
  std::ostringstream out;

  const auto& analysis = result.at("analysis");
  const auto& invariants = analysis.at("invariants");
  out << "Knot: " << (analysis.at("knot_name").is_null() ? "unknown" : analysis.at("knot_name").get<std::string>()) << "\n";
  out << "Crossings: " << invariants.at("crossing_number").get<int>() << "\n";
  out << "Writhe: " << invariants.at("writhe").get<int>() << "\n";
  out << "Determinant: " << (invariants.at("determinant").is_null() ? std::string("n/a") : invariants.at("determinant").dump()) << "\n";
  out << "Signature: " << (invariants.at("signature").is_null() ? std::string("n/a") : invariants.at("signature").dump()) << "\n";
  out << "Alexander: " << invariants.at("alexander_polynomial").get<std::string>() << "\n";

  const auto& hfk = analysis.at("hfk");
  out << "HFK available: " << (hfk.at("available").get<bool>() ? "yes" : "no") << "\n";
  out << "tau: " << (hfk.at("tau").is_null() ? std::string("n/a") : hfk.at("tau").dump()) << "\n";
  out << "epsilon: " << (hfk.at("epsilon").is_null() ? std::string("n/a") : hfk.at("epsilon").dump()) << "\n";

  const auto& obstruction = analysis.at("obstruction");
  out << "Lower bound: " << obstruction.at("lower_bound").get<int>() << "\n";

  if (result.contains("unknotting") && !result.at("unknotting").is_null()) {
    out << "\nUnknotting:\n" << result.at("unknotting").at("conclusion").get<std::string>() << "\n";
  }

  if (result.contains("output_files")) {
    out << "\nArtifacts:\n" << result.at("output_files").dump(2) << "\n";
  }

  return QString::fromStdString(out.str());
}

void MainWindow::populate_crossing_table(int crossing_count, const nlohmann::json& unknotting) {
  crossing_table_->clearContents();
  crossing_table_->setRowCount(crossing_count);

  std::map<int, nlohmann::json> candidate_by_index;
  if (unknotting.is_object() && unknotting.contains("candidate_summaries")) {
    for (const auto& candidate : unknotting.at("candidate_summaries")) {
      candidate_by_index.emplace(candidate.at("candidate_index").get<int>(), candidate);
    }
  }

  for (int row = 0; row < crossing_count; ++row) {
    crossing_table_->setItem(row, 0, new QTableWidgetItem(QString::number(row)));

    const auto it = candidate_by_index.find(row);
    if (it == candidate_by_index.end()) {
      crossing_table_->setItem(row, 1, new QTableWidgetItem("preview"));
      crossing_table_->setItem(row, 2, new QTableWidgetItem("-"));
      crossing_table_->setItem(row, 3, new QTableWidgetItem("-"));
      continue;
    }

    const nlohmann::json& candidate = it->second;
    const QString knot_name = candidate.at("knot_name").is_null()
        ? "unknown"
        : QString::fromStdString(candidate.at("knot_name").get<std::string>());
    const QString is_unknot = candidate.at("is_unknot").is_null()
        ? "?"
        : (candidate.at("is_unknot").get<bool>() ? "yes" : "no");
    const QString method = candidate.at("recognition_method").is_null()
        ? "-"
        : QString::fromStdString(candidate.at("recognition_method").get<std::string>());

    crossing_table_->setItem(row, 1, new QTableWidgetItem(knot_name));
    crossing_table_->setItem(row, 2, new QTableWidgetItem(is_unknot));
    crossing_table_->setItem(row, 3, new QTableWidgetItem(method));
  }
}

void MainWindow::preview_selected_crossing() {
  if (task_runner_.busy()) {
    return;
  }

  const auto items = crossing_table_->selectedItems();
  if (items.isEmpty()) {
    if (last_analysis_result_.is_object() && !last_analysis_result_.empty()) {
      knot_view_->load_scene_bundle(last_analysis_result_);
      knot_view_->highlight_crossing(std::nullopt);
      crossing_detail_->setPlainText("Select a crossing row to preview a single crossing change.");
    }
    return;
  }

  const int crossing_index = crossing_table_->item(items.front()->row(), 0)->text().toInt();
  const std::string raw_text = current_pd_text();
  task_runner_.run(
      QString("Previewing crossing %1").arg(crossing_index),
      [this, raw_text, crossing_index](const knot3d::ProgressCallback&) {
        const knot3d::PDCode pd_code = knot3d::parse_pd_input(raw_text, pipeline_config_.pd);
        return facade_.build_crossing_candidate_preview(pd_code, crossing_index);
      },
      [this, crossing_index](const nlohmann::json& preview) {
        selected_crossing_index_ = crossing_index;
        last_crossing_preview_ = preview;
        knot_view_->load_scene_bundle(preview);
        knot_view_->highlight_crossing(crossing_index);
        crossing_detail_->setPlainText(QString::fromStdString(preview.dump(2)));
      });
}

void MainWindow::load_example(const QString& key) {
  selected_example_ = key;

  if (key == "unknot") {
    pd_editor_->setPlainText(kUnknotPd);
    output_prefix_edit_->setText(QString::fromStdString(output_prefix_for_example("unknot").string()));
    return;
  }

  const std::filesystem::path path = examples_dir() / (key.toStdString() + ".json");
  const QString content = read_file_or_empty(path);
  if (!content.isEmpty()) {
    pd_editor_->setPlainText(content);
    output_prefix_edit_->setText(QString::fromStdString(output_prefix_for_example(key.toStdString()).string()));
    append_log("info", "Loaded example " + key);
    return;
  }

  pd_editor_->setPlainText(kTrefoilPd);
  output_prefix_edit_->setText(QString::fromStdString(default_output_prefix().string()));
  append_log("warn", "Example file not found, fell back to inline trefoil.");
}

void MainWindow::open_pd_file() {
  const QString path = QFileDialog::getOpenFileName(
      this,
      "Open PD File",
      QString::fromStdString(examples_dir().string()),
      "JSON or Text (*.json *.txt *.pd);;All Files (*)");
  if (path.isEmpty()) {
    return;
  }

  const QString content = read_file_or_empty(path.toStdString());
  if (content.isEmpty()) {
    QMessageBox::warning(this, "Open PD File", "Unable to read the selected file.");
    return;
  }

  pd_editor_->setPlainText(content);
  output_prefix_edit_->setText(QString::fromStdString(
      output_prefix_for_example(std::filesystem::path(path.toStdString()).stem().string()).string()));
  append_log("info", "Loaded PD file " + path);
}

void MainWindow::export_analysis_json() {
  if (!last_analysis_result_.is_object()) {
    QMessageBox::information(this, "Export Analysis JSON", "Run analysis first.");
    return;
  }

  const QString path = QFileDialog::getSaveFileName(
      this,
      "Export Analysis JSON",
      QString::fromStdString((current_output_prefix().parent_path() / "analysis.json").string()),
      "JSON Files (*.json)");
  if (path.isEmpty()) {
    return;
  }

  const nlohmann::json payload = last_analysis_result_;
  task_runner_.run(
      "Exporting analysis JSON",
      [this, payload, path](const knot3d::ProgressCallback&) {
        return export_service_.export_json(payload, path.toStdString());
      },
      [this](const std::filesystem::path& exported_path) {
        append_log("info", "Exported analysis JSON to " + QString::fromStdString(exported_path.string()));
      });
}

knot3d::SessionState MainWindow::build_session_state() const {
  knot3d::SessionState state;
  state.pd_text = current_pd_text();
  state.validation_result = last_validation_result_;
  state.analysis_result = last_analysis_result_;
  state.crossing_changes_result = last_crossing_preview_;
  state.selected_crossing_index = selected_crossing_index_;
  state.output_dir = current_output_prefix().parent_path();
  state.display_preferences = knot_view_->display_preferences();
  state.selected_example = selected_example_.isEmpty()
      ? std::optional<std::string> {}
      : std::optional<std::string> {selected_example_.toStdString()};

  try {
    state.pd_code = nlohmann::json(parse_current_pd_code());
    if (last_validation_result_.is_object() && last_validation_result_.contains("normalized_pd")) {
      state.normalized_pd = last_validation_result_.at("normalized_pd");
    } else if (last_analysis_result_.is_object() && last_analysis_result_.contains("normalized_pd")) {
      state.normalized_pd = last_analysis_result_.at("normalized_pd");
    }
    if (last_analysis_result_.is_object() && last_analysis_result_.contains("unknotting")) {
      state.unknotting_result = last_analysis_result_.at("unknotting");
    }
  } catch (const std::exception&) {
    state.pd_code = nlohmann::json::array();
  }

  return state;
}

void MainWindow::save_session() {
  const QString path = QFileDialog::getSaveFileName(
      this,
      "Save Session",
      QString::fromStdString((gui_output_dir() / "session.knot3d.json").string()),
      "Session Files (*.json)");
  if (path.isEmpty()) {
    return;
  }

  const knot3d::SessionState state = build_session_state();
  task_runner_.run(
      "Saving session",
      [this, state, path](const knot3d::ProgressCallback&) {
        return export_service_.export_session(state, path.toStdString());
      },
      [this](const std::filesystem::path& saved_path) {
        append_log("info", "Saved session to " + QString::fromStdString(saved_path.string()));
      });
}

void MainWindow::open_session() {
  const QString path = QFileDialog::getOpenFileName(
      this,
      "Open Session",
      QString::fromStdString(gui_output_dir().string()),
      "Session Files (*.json)");
  if (path.isEmpty()) {
    return;
  }

  task_runner_.run(
      "Opening session",
      [this, path](const knot3d::ProgressCallback&) {
        return session_store_.load(path.toStdString());
      },
      [this, path](const knot3d::SessionState& state) {
        apply_session_state(state);
        append_log("info", "Opened session " + path);
      });
}

void MainWindow::apply_session_state(const knot3d::SessionState& state) {
  pd_editor_->setPlainText(QString::fromStdString(state.pd_text));
  if (state.selected_example.has_value()) {
    selected_example_ = QString::fromStdString(*state.selected_example);
  } else {
    selected_example_.clear();
  }
  if (state.output_dir.has_value()) {
    output_prefix_edit_->setText(QString::fromStdString((state.output_dir.value() / "restored").string()));
  } else {
    output_prefix_edit_->setText(QString::fromStdString(default_output_prefix().string()));
  }
  knot_view_->set_display_preferences(state.display_preferences);
  sync_viewport_preferences(state.display_preferences);
  last_validation_result_ = state.validation_result;
  last_analysis_result_ = state.analysis_result;
  last_crossing_preview_ = state.crossing_changes_result;
  selected_crossing_index_ = state.selected_crossing_index;

  if (state.analysis_result.is_object() && !state.analysis_result.empty()) {
    apply_pipeline_result(state.analysis_result);
    if (state.crossing_changes_result.is_object() && state.selected_crossing_index.has_value()) {
      knot_view_->load_scene_bundle(state.crossing_changes_result);
      knot_view_->highlight_crossing(state.selected_crossing_index);
      crossing_detail_->setPlainText(QString::fromStdString(state.crossing_changes_result.dump(2)));
      if (*state.selected_crossing_index >= 0 && *state.selected_crossing_index < crossing_table_->rowCount()) {
        const QSignalBlocker blocker(crossing_table_);
        crossing_table_->selectRow(*state.selected_crossing_index);
      }
    }
  } else {
    diagram_view_->clear();
    knot_view_->clear();
    analysis_summary_->setPlainText(QString::fromStdString(state.validation_result.dump(2)));
    populate_crossing_table(state.validation_result.value("crossing_count", 0), nlohmann::json());
    crossing_detail_->setPlainText("Validation restored. Run analysis to generate previews.");
  }
}

void MainWindow::show_about() {
  const nlohmann::json versions = facade_.get_engine_versions();
  QMessageBox::information(
      this,
      "About knot3d++",
      QString("knot3d++ Workbench\n\nEngine: %1\nBackend: %2")
          .arg(QString::fromStdString(versions.at("engine").get<std::string>()))
          .arg(QString::fromStdString(versions.at("geometry_backend").get<std::string>())));
}

void MainWindow::show_preferences() {
  const knot3d::ViewportDisplayPreferences preferences = knot_view_->display_preferences();
  QMessageBox::information(
      this,
      "Preferences",
      QString("Active output prefix:\n%1\n\nTube radius: %2\nAxes: %3\nLighting: %4\n\nCompute backend: cpu")
          .arg(output_prefix_edit_->text())
          .arg(preferences.tube_radius, 0, 'f', 3)
          .arg(preferences.show_axes ? "visible" : "hidden")
          .arg(QString::fromStdString(preferences.lighting_preset)));
}

}  // namespace knot3d::gui

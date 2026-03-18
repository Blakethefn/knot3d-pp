#pragma once

#include "engine_facade.hpp"

#include <QMessageBox>
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QWidget>

#include <exception>
#include <functional>
#include <utility>

namespace knot3d::gui {

class TaskRunner {
public:
  using BusyHandler = std::function<void(bool, const QString&)>;
  using ProgressHandler = std::function<void(int, const QString&)>;
  using LogHandler = std::function<void(const QString&, const QString&)>;

  TaskRunner(
      QWidget* owner,
      BusyHandler busy_handler,
      ProgressHandler progress_handler,
      LogHandler log_handler)
      : owner_(owner),
        busy_handler_(std::move(busy_handler)),
        progress_handler_(std::move(progress_handler)),
        log_handler_(std::move(log_handler)) {}

  [[nodiscard]] bool busy() const noexcept {
    return busy_;
  }

  template <typename Work, typename Success>
  void run(const QString& title, Work work, Success on_success) {
    if (busy_) {
      log_handler_("warn", "A task is already running.");
      return;
    }

    busy_ = true;
    busy_handler_(true, title);
    log_handler_("info", title);

    QPointer<QWidget> owner = owner_;
    const BusyHandler busy_handler = busy_handler_;
    const ProgressHandler progress_handler = progress_handler_;
    const LogHandler log_handler = log_handler_;

    auto* thread = QThread::create(
        [this, owner, title, busy_handler, progress_handler, log_handler, work = std::move(work), on_success = std::move(on_success)]() mutable {
          try {
            const knot3d::ProgressCallback progress = [owner, progress_handler, log_handler](const std::string& message, int percent) {
              if (!owner) {
                return;
              }

              const QString progress_message = QString::fromStdString(message);
              QMetaObject::invokeMethod(
                  owner,
                  [progress_handler, log_handler, progress_message, percent]() {
                    progress_handler(percent, progress_message);
                    log_handler("info", QString("[%1%] %2").arg(percent).arg(progress_message));
                  },
                  Qt::QueuedConnection);
            };

            const auto result = work(progress);
            if (!owner) {
              return;
            }

            QMetaObject::invokeMethod(
                owner,
                [this, title, busy_handler, on_success = std::move(on_success), result]() mutable {
                  on_success(result);
                  busy_ = false;
                  busy_handler(false, title + " complete");
                },
                Qt::QueuedConnection);
          } catch (const std::exception& error) {
            if (!owner) {
              return;
            }

            const QString message = QString::fromUtf8(error.what());
            QMetaObject::invokeMethod(
                owner,
                [this, owner, title, message, busy_handler, log_handler]() {
                  busy_ = false;
                  busy_handler(false, title + " failed");
                  log_handler("error", title + ": " + message);
                  QMessageBox::critical(owner, title, message);
                },
                Qt::QueuedConnection);
          }
        });

    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
  }

private:
  QWidget* owner_ {};
  BusyHandler busy_handler_;
  ProgressHandler progress_handler_;
  LogHandler log_handler_;
  bool busy_ {false};
};

}  // namespace knot3d::gui

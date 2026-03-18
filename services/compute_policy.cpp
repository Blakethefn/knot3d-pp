#include "compute_policy.hpp"

#include <algorithm>
#include <cmath>
#include <thread>

#include <nlohmann/json.hpp>

namespace knot3d {
namespace {

[[nodiscard]] int clamp_usage(int value) {
  return std::max(1, std::min(100, value));
}

}  // namespace

ComputePreferences ComputePreferences::from_values(
    const std::string& backend,
    int cpu_max_usage,
    int gpu_max_usage) {
  const std::string normalized = (backend == "cpu" || backend == "gpu" || backend == "auto") ? backend : "auto";
  return ComputePreferences {
      .backend = normalized,
      .cpu_max_usage_percent = clamp_usage(cpu_max_usage),
      .gpu_max_usage_percent = clamp_usage(gpu_max_usage),
  };
}

ComputeRuntimeGuard::ComputeRuntimeGuard(const ComputeRuntime& runtime) : runtime_(runtime) {}
ComputeRuntimeGuard::~ComputeRuntimeGuard() = default;

ComputeRuntime resolve_compute_runtime(const ComputePreferences& preferences) {
  const int logical_cpu_count = std::max(1u, std::thread::hardware_concurrency());
  const int cpu_thread_limit = std::max(
      1,
      static_cast<int>(std::ceil(static_cast<double>(logical_cpu_count) *
                                 static_cast<double>(preferences.cpu_max_usage_percent) / 100.0)));

  ComputeRuntime runtime {
      .requested_backend = preferences.backend,
      .active_backend = "cpu",
      .cpu_max_usage_percent = preferences.cpu_max_usage_percent,
      .cpu_thread_limit = cpu_thread_limit,
      .logical_cpu_count = logical_cpu_count,
      .gpu_max_usage_percent = preferences.gpu_max_usage_percent,
      .gpu_available = false,
  };

  if (preferences.backend == "gpu") {
    runtime.notes.push_back("GPU compute was requested, but GPU support is not implemented in this C++ build.");
  } else if (preferences.backend == "auto") {
    runtime.notes.push_back("Auto backend resolved to CPU.");
  }
  if (preferences.cpu_max_usage_percent < 100) {
    runtime.notes.push_back(
        "CPU usage is capped to " + std::to_string(cpu_thread_limit) + " logical thread(s).");
  }
  return runtime;
}

void to_json(nlohmann::json& json, const ComputePreferences& preferences) {
  json = nlohmann::json {
      {"backend", preferences.backend},
      {"cpu_max_usage_percent", preferences.cpu_max_usage_percent},
      {"gpu_max_usage_percent", preferences.gpu_max_usage_percent},
  };
}

void to_json(nlohmann::json& json, const ComputeRuntime& runtime) {
  json = nlohmann::json {
      {"requested_backend", runtime.requested_backend},
      {"active_backend", runtime.active_backend},
      {"cpu_max_usage_percent", runtime.cpu_max_usage_percent},
      {"cpu_thread_limit", runtime.cpu_thread_limit},
      {"logical_cpu_count", runtime.logical_cpu_count},
      {"gpu_max_usage_percent", runtime.gpu_max_usage_percent},
      {"gpu_available", runtime.gpu_available},
      {"notes", runtime.notes},
  };
}

}  // namespace knot3d

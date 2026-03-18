#include "compute_policy.hpp"

#include "test_support.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

namespace {

bool contains_note(const std::vector<std::string>& notes, const std::string& expected) {
  return std::any_of(
      notes.begin(),
      notes.end(),
      [&](const std::string& note) { return note.find(expected) != std::string::npos; });
}

}  // namespace

int main() {
  const knot3d::ComputePreferences normalized = knot3d::ComputePreferences::from_values("banana", 0, 200);
  require(normalized.backend == "auto", "Unknown backends should normalize to auto");
  require(normalized.cpu_max_usage_percent == 1, "CPU usage should clamp to the lower bound");
  require(normalized.gpu_max_usage_percent == 100, "GPU usage should clamp to the upper bound");

  const knot3d::ComputeRuntime normalized_runtime = knot3d::resolve_compute_runtime(normalized);
  require(normalized_runtime.requested_backend == "auto", "Normalized runtime should preserve the normalized backend");
  require(normalized_runtime.active_backend == "cpu", "Auto should resolve to CPU in the current build");
  require(normalized_runtime.cpu_thread_limit == 1, "A 1 percent CPU cap should resolve to a single worker thread");
  require(
      contains_note(normalized_runtime.notes, "Auto backend resolved to CPU."),
      "Auto runtime should explain why CPU was chosen");
  require(
      contains_note(normalized_runtime.notes, "CPU usage is capped to 1 logical thread"),
      "Low CPU usage caps should be surfaced in runtime notes");

  const unsigned int detected_threads = std::max(1u, std::thread::hardware_concurrency());
  const knot3d::ComputePreferences throttled_prefs = knot3d::ComputePreferences::from_values("cpu", 50, 25);
  const knot3d::ComputeRuntime throttled_runtime = knot3d::resolve_compute_runtime(throttled_prefs);
  const int expected_thread_limit = std::max(
      1,
      static_cast<int>(std::ceil(
          static_cast<double>(detected_threads) *
          static_cast<double>(throttled_prefs.cpu_max_usage_percent) / 100.0)));
  require(throttled_runtime.requested_backend == "cpu", "CPU preferences should stay on the CPU backend");
  require(
      throttled_runtime.cpu_thread_limit == expected_thread_limit,
      "CPU thread limits should respect the configured usage percentage");

  const knot3d::ComputeRuntime gpu_runtime =
      knot3d::resolve_compute_runtime(knot3d::ComputePreferences::from_values("gpu", 75, 30));
  require(gpu_runtime.requested_backend == "gpu", "GPU requests should be preserved in runtime reporting");
  require(gpu_runtime.active_backend == "cpu", "GPU requests should fall back to CPU in the current build");
  require(!gpu_runtime.gpu_available, "GPU support should report unavailable in the current build");
  require(
      contains_note(gpu_runtime.notes, "GPU compute was requested"),
      "GPU fallback should be called out in runtime notes");

  return 0;
}

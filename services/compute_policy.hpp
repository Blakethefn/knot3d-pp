#pragma once

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string>
#include <vector>

namespace knot3d {

struct ComputePreferences {
  std::string backend {"auto"};
  int cpu_max_usage_percent {100};
  int gpu_max_usage_percent {100};

  [[nodiscard]] static ComputePreferences from_values(
      const std::string& backend = "auto",
      int cpu_max_usage_percent = 100,
      int gpu_max_usage_percent = 100);
};

struct ComputeRuntime {
  std::string requested_backend {"auto"};
  std::string active_backend {"cpu"};
  int cpu_max_usage_percent {100};
  int cpu_thread_limit {1};
  int logical_cpu_count {1};
  int gpu_max_usage_percent {100};
  bool gpu_available {false};
  std::vector<std::string> notes {};
};

class ComputeRuntimeGuard {
public:
  explicit ComputeRuntimeGuard(const ComputeRuntime& runtime);
  ~ComputeRuntimeGuard();

private:
  ComputeRuntime runtime_;
};

[[nodiscard]] ComputeRuntime resolve_compute_runtime(const ComputePreferences& preferences);

void to_json(nlohmann::json& json, const ComputePreferences& preferences);
void to_json(nlohmann::json& json, const ComputeRuntime& runtime);

}  // namespace knot3d

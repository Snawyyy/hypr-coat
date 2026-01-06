#pragma once

#include "command-runner.hpp"
#include "../core/debug-log.hpp"
#include <string>
#include <vector>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <sstream>

/**
 * Centralized manager for external application communication.
 * All data fetching from external apps goes through here.
 * 
 * Features:
 * - Type-safe app integrations
 * - Result caching with TTL
 * - Async with callbacks
 * - Thread-safe
 */
class SocketManager {
 public:
  static SocketManager& get() {
    static SocketManager instance;
    return instance;
  }

  // ========================================================================
  // EasyEffects Integration
  // ========================================================================

  struct EasyEffectsData {
    std::vector<std::string> outputPresets;
    std::vector<std::string> inputPresets;
    bool valid = false;
  };

  /**
   * Get EasyEffects presets asynchronously.
   * Callback is invoked from background thread!
   */
  void getEasyEffectsPresets(std::function<void(EasyEffectsData)> callback) {
    DLOG("SocketManager: fetching EasyEffects presets");

    CommandRunner::runAsync("easyeffects -p", [callback](CommandRunner::Result result) {
      EasyEffectsData data;
      
      // Even if exit code is bad (e.g. 255), if we got valid output, try to use it.
      // This handles cases where timeout/shell environment causes weird exit codes
      // but the tool actually ran.
      if (!result.output.empty()) {
        data = parseEasyEffectsOutput(result.output);
        if (data.valid) {
             DLOG("SocketManager: successfully parsed " + std::to_string(data.outputPresets.size()) + 
             " output presets (exit code: " + std::to_string(result.exitCode) + ")");
        } 
      }
      
      if (!data.valid) {
        DLOG("SocketManager: failed to get presets. Exit: " + std::to_string(result.exitCode) + 
             ", Output len: " + std::to_string(result.output.length()));
      }

      if (callback) {
        callback(data);
      }
    }, 2);
  }

  /**
   * Get EasyEffects presets synchronously (blocks for up to 2s).
   * Use sparingly - prefer async version.
   */
  EasyEffectsData getEasyEffectsPresetsSync() {
    DLOG("SocketManager: fetching EasyEffects presets (sync)");
    auto result = CommandRunner::run("easyeffects -p", 2);
    
    if (result.success) {
      return parseEasyEffectsOutput(result.output);
    }
    return {};
  }

  /**
   * Load an EasyEffects preset by name.
   */
  void loadEasyEffectsPreset(const std::string& presetName) {
    DLOG("SocketManager: loading preset '" + presetName + "'");
    std::string cmd = "easyeffects -l \"" + presetName + "\"";
    CommandRunner::runAsync(cmd, nullptr, 2);
  }

  // ========================================================================
  // Future integrations can be added here:
  // - PipeWire/PulseAudio volume control
  // - Bluetooth device info
  // - Network status
  // - etc.
  // ========================================================================

 private:
  SocketManager() = default;
  ~SocketManager() = default;
  SocketManager(const SocketManager&) = delete;
  SocketManager& operator=(const SocketManager&) = delete;

  static EasyEffectsData parseEasyEffectsOutput(const std::string& output) {
    EasyEffectsData data;
    std::istringstream stream(output);
    std::string line;
    bool inOutputSection = false;
    bool inInputSection = false;

    while (std::getline(stream, line)) {
      // Trim trailing whitespace
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
        line.pop_back();
      }

      // Detect section headers
      if (line.find("Output presets:") != std::string::npos) {
        inOutputSection = true;
        inInputSection = false;
        continue;
      }
      if (line.find("Input presets:") != std::string::npos ||
          line.find("input presets") != std::string::npos) {
        inOutputSection = false;
        inInputSection = true;
        continue;
      }
      if (line.find("No output presets") != std::string::npos ||
          line.find("No input presets") != std::string::npos) {
        continue;
      }

      // Parse preset lines: "1    PresetName"
      if ((inOutputSection || inInputSection) && !line.empty()) {
        std::istringstream lineStream(line);
        int id;
        if (lineStream >> id) {
          std::string name;
          std::getline(lineStream >> std::ws, name);
          if (!name.empty() && name != "No presets available") {
            if (inOutputSection) {
              data.outputPresets.push_back(name);
            } else if (inInputSection) {
              data.inputPresets.push_back(name);
            }
          }
        }
      }
    }

    data.valid = !data.outputPresets.empty() || !data.inputPresets.empty();
    return data;
  }
};

#pragma once

#include "../widgets/element.hpp"
#include <vector>
#include <memory>
#include <string>
#include <mutex>
#include <atomic>

/**
 * Radial preset picker for EasyEffects.
 * Uses SocketManager for centralized app communication.
 */
class PresetPicker : public Element {
 public:
  PresetPicker();
  ~PresetPicker() override = default;  // No manual cleanup needed!

  // Element overrides
  void draw(cairo_t* cr) override;
  bool onMouseDown(const Vector2D& pos) override;
  bool onMouseUp(const Vector2D& pos) override;
  void onMouseEnter() override;
  void onMouseLeave() override;
  void onMouseMove(const Vector2D& pos) override;
  void refresh() override;
  void toggle() override;

  void refreshPresets();

 private:
  // Thread-safe preset access
  void setPresets(const std::vector<std::string>& presets);
  std::vector<std::string> getPresets() const;

  // UI building
  void buildUI();

  // State
  std::vector<std::shared_ptr<Element>> m_children;
  std::vector<std::string> m_presets;
  mutable std::mutex m_mutex;
  std::atomic<bool> m_isFetching{false};
  Vector2D m_center{0, 0};
};

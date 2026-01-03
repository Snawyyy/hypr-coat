#pragma once

#include "element.hpp"
#include "../core/theme.hpp"
#include "../core/animation.hpp"
#include <functional>

/**
 * Toggle switch widget (on/off).
 */
class Toggle : public Element {
 public:
  Toggle(bool initial = false);
  ~Toggle() override = default;

  void draw(cairo_t* cr) override;
  bool onMouseDown(const Vector2D& pos) override;
  bool onMouseUp(const Vector2D& pos) override;
  void onMouseEnter() override;
  void onMouseLeave() override;

  // State
  bool isOn() const { return m_on; }
  void setOn(bool on);
  void toggle();

  // Callback
  void setOnChange(std::function<void(bool)> callback) {
    m_onChange = callback;
  }

 private:
  bool m_on = false;
  float m_animProgress = 0.0f;  // 0 = off, 1 = on
  std::function<void(bool)> m_onChange;
};

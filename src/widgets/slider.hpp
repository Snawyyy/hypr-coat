#pragma once

#include "element.hpp"
#include "../core/theme.hpp"
#include <functional>

/**
 * Slider widget for selecting a value in a range.
 */
class Slider : public Element {
 public:
  Slider(float min = 0.0f, float max = 1.0f, float initial = 0.5f);
  ~Slider() override = default;

  void draw(cairo_t* cr) override;
  bool onMouseDown(const Vector2D& pos) override;
  bool onMouseUp(const Vector2D& pos) override;
  void onMouseMove(const Vector2D& pos) override;
  void onMouseEnter() override;
  void onMouseLeave() override;

  // Value access
  float getValue() const { return m_value; }
  void setValue(float value);

  // Range
  void setRange(float min, float max) { m_min = min; m_max = max; }
  float getMin() const { return m_min; }
  float getMax() const { return m_max; }

  // Callback when value changes
  void setOnChange(std::function<void(float)> callback) {
    m_onChange = callback;
  }

  // Appearance
  void setTrackHeight(float height) { m_trackHeight = height; }
  void setKnobRadius(float radius) { m_knobRadius = radius; }

 private:
  float valueToX(float value) const;
  float xToValue(float x) const;

  float m_min = 0.0f;
  float m_max = 1.0f;
  float m_value = 0.5f;

  float m_trackHeight = 4.0f;
  float m_knobRadius = 8.0f;
  bool m_dragging = false;

  std::function<void(float)> m_onChange;
};

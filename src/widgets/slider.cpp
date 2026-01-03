#include "slider.hpp"
#include <algorithm>
#include <cmath>

Slider::Slider(float min, float max, float initial)
    : m_min(min), m_max(max), m_value(initial) {
  m_size = {150, 24};  // Default size
}

void Slider::setValue(float value) {
  float oldValue = m_value;
  m_value = std::clamp(value, m_min, m_max);
  if (m_value != oldValue && m_onChange) {
    m_onChange(m_value);
  }
}

float Slider::valueToX(float value) const {
  float normalized = (value - m_min) / (m_max - m_min);
  return m_pos.x + m_knobRadius + normalized * (m_size.x - 2 * m_knobRadius);
}

float Slider::xToValue(float x) const {
  float normalized = (x - m_pos.x - m_knobRadius) / (m_size.x - 2 * m_knobRadius);
  normalized = std::clamp(normalized, 0.0f, 1.0f);
  return m_min + normalized * (m_max - m_min);
}

void Slider::draw(cairo_t* cr) {
  Theme& theme = Theme::get();

  float trackY = m_pos.y + (m_size.y - m_trackHeight) / 2.0f;
  float knobX = valueToX(m_value);
  float knobY = m_pos.y + m_size.y / 2.0f;

  // Draw track background
  float trackRadius = m_trackHeight / 2.0f;
  cairo_set_source_rgba(cr, theme.secondary.r, theme.secondary.g,
                        theme.secondary.b, theme.secondary.a);
  cairo_new_path(cr);
  cairo_arc(cr, m_pos.x + trackRadius, trackY + trackRadius, trackRadius,
            M_PI / 2.0, 3.0 * M_PI / 2.0);
  cairo_arc(cr, m_pos.x + m_size.x - trackRadius, trackY + trackRadius,
            trackRadius, -M_PI / 2.0, M_PI / 2.0);
  cairo_close_path(cr);
  cairo_fill(cr);

  // Draw filled portion
  cairo_set_source_rgba(cr, theme.primary.r, theme.primary.g,
                        theme.primary.b, theme.primary.a);
  cairo_new_path(cr);
  cairo_arc(cr, m_pos.x + trackRadius, trackY + trackRadius, trackRadius,
            M_PI / 2.0, 3.0 * M_PI / 2.0);
  cairo_line_to(cr, knobX, trackY);
  cairo_line_to(cr, knobX, trackY + m_trackHeight);
  cairo_close_path(cr);
  cairo_fill(cr);

  // Draw knob
  float knobAlpha = m_hovered || m_dragging ? 1.0f : 0.9f;
  float knobScale = m_dragging ? 1.15f : (m_hovered ? 1.1f : 1.0f);
  float actualRadius = m_knobRadius * knobScale;

  // Knob shadow
  cairo_set_source_rgba(cr, 0, 0, 0, 0.3);
  cairo_new_path(cr);
  cairo_arc(cr, knobX, knobY + 1, actualRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);

  // Knob fill
  cairo_set_source_rgba(cr, theme.text.r, theme.text.g, theme.text.b, knobAlpha);
  cairo_new_path(cr);
  cairo_arc(cr, knobX, knobY, actualRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);

  // Knob border
  cairo_set_source_rgba(cr, theme.primary.r, theme.primary.g,
                        theme.primary.b, 0.5);
  cairo_set_line_width(cr, 2.0);
  cairo_new_path(cr);
  cairo_arc(cr, knobX, knobY, actualRadius, 0, 2.0 * M_PI);
  cairo_stroke(cr);
}

bool Slider::onMouseDown(const Vector2D& pos) {
  if (!contains(pos)) return false;
  m_dragging = true;
  setValue(xToValue(pos.x));
  return true;
}

bool Slider::onMouseUp(const Vector2D& /*pos*/) {
  m_dragging = false;
  return true;
}

void Slider::onMouseMove(const Vector2D& pos) {
  if (m_dragging) {
    setValue(xToValue(pos.x));
  }
}

void Slider::onMouseEnter() {
  m_hovered = true;
}

void Slider::onMouseLeave() {
  m_hovered = false;
  m_dragging = false;
}

#include "toggle.hpp"
#include <cmath>

Toggle::Toggle(bool initial) : m_on(initial) {
  m_animProgress = initial ? 1.0f : 0.0f;
  m_size = {48, 24};  // Default iOS-style size
}

void Toggle::setOn(bool on) {
  if (m_on == on) return;
  m_on = on;

  // Animate the transition
  float target = on ? 1.0f : 0.0f;
  Animator::get().animate(&m_animProgress, m_animProgress, target,
                          Theme::get().animationDurationMs, EasingType::EaseOut);

  if (m_onChange) {
    m_onChange(m_on);
  }
}

void Toggle::toggle() {
  setOn(!m_on);
}

void Toggle::draw(cairo_t* cr) {
  Theme& theme = Theme::get();

  float x = m_pos.x;
  float y = m_pos.y;
  float w = m_size.x;
  float h = m_size.y;
  float r = h / 2.0f;

  // Background track - interpolate color based on animation
  float offR = theme.secondary.r;
  float offG = theme.secondary.g;
  float offB = theme.secondary.b;
  float onR = theme.success.r;
  float onG = theme.success.g;
  float onB = theme.success.b;

  float bgR = offR + (onR - offR) * m_animProgress;
  float bgG = offG + (onG - offG) * m_animProgress;
  float bgB = offB + (onB - offB) * m_animProgress;
  float bgA = m_hovered ? 1.0f : 0.9f;

  cairo_set_source_rgba(cr, bgR, bgG, bgB, bgA);

  // Draw rounded track
  cairo_new_path(cr);
  cairo_arc(cr, x + r, y + r, r, M_PI / 2.0, 3.0 * M_PI / 2.0);
  cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, M_PI / 2.0);
  cairo_close_path(cr);
  cairo_fill(cr);

  // Draw knob
  float knobPadding = 2.0f;
  float knobR = r - knobPadding;
  float knobMinX = x + r;
  float knobMaxX = x + w - r;
  float knobX = knobMinX + (knobMaxX - knobMinX) * m_animProgress;
  float knobY = y + r;

  // Knob shadow
  cairo_set_source_rgba(cr, 0, 0, 0, 0.2);
  cairo_new_path(cr);
  cairo_arc(cr, knobX, knobY + 1, knobR, 0, 2.0 * M_PI);
  cairo_fill(cr);

  // Knob
  cairo_set_source_rgba(cr, theme.text.r, theme.text.g, theme.text.b, 1.0);
  cairo_new_path(cr);
  cairo_arc(cr, knobX, knobY, knobR, 0, 2.0 * M_PI);
  cairo_fill(cr);
}

bool Toggle::onMouseDown(const Vector2D& pos) {
  if (!contains(pos)) return false;
  return true;
}

bool Toggle::onMouseUp(const Vector2D& pos) {
  if (contains(pos)) {
    toggle();
    return true;
  }
  return false;
}

void Toggle::onMouseEnter() {
  m_hovered = true;
}

void Toggle::onMouseLeave() {
  m_hovered = false;
}

#include "radial-menu.hpp"
#include "button.hpp"
#include "../managers/asset-manager.hpp"
#include <cmath>
#include <algorithm>

RadialMenu::RadialMenu() {
  m_visible = false;
}

void RadialMenu::setItems(const std::vector<Item>& items) {
  m_items = items;
  m_itemButtons.clear();

  for (size_t i = 0; i < m_items.size(); ++i) {
    auto btn = std::make_shared<Button>(
      Vector2D{0, 0},
      Vector2D{m_itemSize, m_itemSize},
      CHyprColor{0, 0, 0, 0},
      m_items[i].label,
      m_items[i].callback,
      0.0f
    );

    if (!m_items[i].iconPath.empty()) {
      btn->setIcons(m_items[i].iconPath, m_items[i].activeIconPath);
    }
    m_itemButtons.push_back(btn);
  }

  // Arrange items in circle
  size_t n = m_itemButtons.size();
  for (size_t i = 0; i < n; ++i) {
    float angle = (static_cast<float>(i) * 2.0f * static_cast<float>(M_PI) /
                   static_cast<float>(n)) - static_cast<float>(M_PI) / 2.0f;
    float x = m_center.x + m_radius * std::cos(angle) - m_itemSize / 2.0f;
    float y = m_center.y + m_radius * std::sin(angle) - m_itemSize / 2.0f;
    m_itemButtons[i]->setPos({x, y});
  }
}

void RadialMenu::clearItems() {
  m_items.clear();
  m_itemButtons.clear();
}

int RadialMenu::calculateClosestItem(const Vector2D& mouseLocal) {
  if (m_items.empty()) return -1;

  Vector2D delta = {mouseLocal.x - m_center.x, mouseLocal.y - m_center.y};
  float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y);

  if (dist <= m_innerRadius) return -1;

  float angle = std::atan2(delta.y, delta.x);
  float relAngle = angle + static_cast<float>(M_PI) / 2.0f;
  while (relAngle < 0) relAngle += 2.0f * static_cast<float>(M_PI);
  while (relAngle > 2.0f * static_cast<float>(M_PI)) {
    relAngle -= 2.0f * static_cast<float>(M_PI);
  }

  int n = static_cast<int>(m_items.size());
  float step = (2.0f * static_cast<float>(M_PI)) / static_cast<float>(n);
  return static_cast<int>(std::round(relAngle / step)) % n;
}

void RadialMenu::draw(cairo_t* cr) {
  if (!m_visible) return;

  // Calculate mouse position relative to center
  // This would normally come from the input system
  // For now we store it during onMouseMove
  Vector2D mouseLocal = m_lastMousePos;
  Vector2D delta = {mouseLocal.x - m_center.x, mouseLocal.y - m_center.y};
  float mouseDist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
  float mouseAngle = std::atan2(delta.y, delta.x);
  float intensity = std::clamp(
    (mouseDist - m_innerRadius) / (m_radius - m_innerRadius), 0.0f, 1.2f);

  // Draw connectors
  if (m_showConnectors) {
    drawConnectors(cr, mouseAngle, intensity);
  }

  // Draw outer circle guide
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.1);
  cairo_set_line_width(cr, 1.0);
  cairo_new_path(cr);
  cairo_arc(cr, m_center.x, m_center.y, m_radius, 0, 2.0 * M_PI);
  cairo_stroke(cr);

  // Draw center gradient
  if (m_showGradient) {
    drawCenterGradient(cr, intensity);
  }

  // Draw inner circle
  cairo_set_source_rgba(cr, 0.25, 0.05, 0.05, 0.95);
  cairo_new_path(cr);
  cairo_arc(cr, m_center.x, m_center.y, m_innerRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);

  // Draw inner outline
  CHyprColor primary = Theme::get().primary;
  cairo_set_source_rgba(cr, primary.r, primary.g, primary.b,
                        0.3 + intensity * 0.4);
  cairo_new_path(cr);
  cairo_arc(cr, m_center.x, m_center.y, m_innerRadius, 0, 2.0 * M_PI);
  cairo_stroke(cr);

  // Draw tether
  if (m_showTether) {
    drawTether(cr, mouseLocal);
  }

  // Draw items
  drawItems(cr);
}

void RadialMenu::drawConnectors(cairo_t* cr, float mouseAngle, float intensity) {
  CHyprColor primary = Theme::get().primary;

  for (size_t i = 0; i < m_itemButtons.size(); ++i) {
    if (!m_itemButtons[i]) continue;

    Vector2D btnPos = m_itemButtons[i]->getPos();
    Vector2D btnSize = m_itemButtons[i]->getSize();
    Vector2D btnCenter = {btnPos.x + btnSize.x / 2.0f,
                          btnPos.y + btnSize.y / 2.0f};

    float btnAngle = std::atan2(btnCenter.y - m_center.y,
                                btnCenter.x - m_center.x);
    float angleDiff = mouseAngle - btnAngle;
    while (angleDiff > static_cast<float>(M_PI)) {
      angleDiff -= 2.0f * static_cast<float>(M_PI);
    }
    while (angleDiff < -static_cast<float>(M_PI)) {
      angleDiff += 2.0f * static_cast<float>(M_PI);
    }

    float absDiff = std::abs(angleDiff);
    float proximity = 1.0f - (absDiff / (static_cast<float>(M_PI) / 2.0f));
    proximity = std::clamp(proximity, 0.0f, 1.0f);

    float weight = 1.0f + proximity * intensity * 4.0f;
    float alpha = 0.15f + proximity * intensity * 0.45f;

    cairo_set_source_rgba(cr, primary.r, primary.g, primary.b, alpha);
    cairo_set_line_width(cr, weight);
    cairo_move_to(cr, m_center.x, m_center.y);
    cairo_line_to(cr, btnCenter.x, btnCenter.y);
    cairo_stroke(cr);
  }
}

void RadialMenu::drawCenterGradient(cairo_t* cr, float intensity) {
  float gradientGrow = intensity * 40.0f;
  float currentRadius = m_innerRadius + gradientGrow;

  CHyprColor primary = Theme::get().primary;

  cairo_pattern_t* pat = cairo_pattern_create_radial(
    m_center.x, m_center.y, 0,
    m_center.x, m_center.y, currentRadius);

  cairo_pattern_add_color_stop_rgba(pat, 0.0, primary.r, primary.g * 0.8f,
                                    primary.b * 0.4f, 0.4 + intensity * 0.3);
  cairo_pattern_add_color_stop_rgba(pat, 0.4, primary.r, primary.g * 0.4f,
                                    0.0, 0.2 + intensity * 0.2);
  cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.3, 0.0, 0.0, 0.0);

  cairo_set_source(cr, pat);
  cairo_new_path(cr);
  cairo_arc(cr, m_center.x, m_center.y, currentRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);
}

void RadialMenu::drawTether(cairo_t* cr, const Vector2D& mouseLocal) {
  Vector2D diff = {mouseLocal.x - m_center.x, mouseLocal.y - m_center.y};
  float len = std::sqrt(diff.x * diff.x + diff.y * diff.y);
  if (len <= 5.0f) return;

  CHyprColor accent = Theme::get().accent;
  Vector2D dir = {diff.x / len, diff.y / len};
  float step = 12.0f;
  float dotSize = 3.5f - len / 400.0f;
  if (dotSize < 1.5f) dotSize = 1.5f;

  cairo_set_source_rgba(cr, accent.r, accent.g, accent.b, 0.8);
  for (float d = step; d < len; d += step) {
    Vector2D dotPos = {m_center.x + dir.x * d, m_center.y + dir.y * d};
    cairo_new_path(cr);
    cairo_arc(cr, dotPos.x, dotPos.y, dotSize / 2.0f, 0, 2.0 * M_PI);
    cairo_fill(cr);
  }
}

void RadialMenu::drawItems(cairo_t* cr) {
  for (auto& btn : m_itemButtons) {
    if (btn) btn->draw(cr);
  }
}

bool RadialMenu::onMouseDown(const Vector2D& pos) {
  if (!m_visible || !contains(pos)) return false;

  for (auto& btn : m_itemButtons) {
    if (btn && btn->contains(pos)) {
      return btn->onMouseDown(pos);
    }
  }
  return false;
}

bool RadialMenu::onMouseUp(const Vector2D& pos) {
  for (auto& btn : m_itemButtons) {
    if (btn && btn->contains(pos)) {
      return btn->onMouseUp(pos);
    }
  }
  return false;
}

void RadialMenu::onMouseMove(const Vector2D& pos) {
  m_lastMousePos = pos;

  Vector2D delta = {pos.x - m_center.x, pos.y - m_center.y};
  float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y);

  // Check for trigger (selection by distance)
  if (dist > m_triggerRadius && !m_items.empty()) {
    int idx = calculateClosestItem(pos);
    if (idx >= 0 && idx < static_cast<int>(m_items.size())) {
      if (m_items[idx].callback) {
        m_items[idx].callback();
      }
      setVisible(false);
      return;
    }
  }

  // Update item positions based on mouse proximity
  m_hoveredIndex = calculateClosestItem(pos);
  float intensity = std::clamp(
    (dist - m_innerRadius) / (m_radius - m_innerRadius), 0.0f, 1.0f);
  float maxShorten = 0.5f;
  float mouseAngle = std::atan2(delta.y, delta.x);

  size_t n = m_itemButtons.size();
  for (size_t i = 0; i < n; ++i) {
    if (!m_itemButtons[i]) continue;

    float baseAngle = (static_cast<float>(i) * 2.0f * static_cast<float>(M_PI) /
                       static_cast<float>(n)) - static_cast<float>(M_PI) / 2.0f;

    float angleDiff = mouseAngle - baseAngle;
    while (angleDiff > static_cast<float>(M_PI)) {
      angleDiff -= 2.0f * static_cast<float>(M_PI);
    }
    while (angleDiff < -static_cast<float>(M_PI)) {
      angleDiff += 2.0f * static_cast<float>(M_PI);
    }

    float normDiff = std::abs(angleDiff) / static_cast<float>(M_PI);
    float currentRadius = m_radius * (1.0f - normDiff * maxShorten * intensity);

    float x = m_center.x + currentRadius * std::cos(baseAngle) - m_itemSize / 2.0f;
    float y = m_center.y + currentRadius * std::sin(baseAngle) - m_itemSize / 2.0f;
    m_itemButtons[i]->setPos({x, y});

    // Update hover state
    bool isHovered = (static_cast<int>(i) == m_hoveredIndex);
    if (isHovered && !m_itemButtons[i]->isHovered()) {
      m_itemButtons[i]->onMouseEnter();
    } else if (!isHovered && m_itemButtons[i]->isHovered()) {
      m_itemButtons[i]->onMouseLeave();
    }
  }
}

void RadialMenu::onMouseEnter() {
  m_hovered = true;
}

void RadialMenu::onMouseLeave() {
  m_hovered = false;
  m_hoveredIndex = -1;
  for (auto& btn : m_itemButtons) {
    if (btn && btn->isHovered()) btn->onMouseLeave();
  }
}

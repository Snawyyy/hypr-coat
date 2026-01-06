#include "preset-picker.hpp"
#include "../widgets/button.hpp"
#include "../managers/socket-manager.hpp"
#include "../core/debug-log.hpp"
#include "../core/theme.hpp"
#include "ui-manager.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/helpers/Monitor.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>


#include <cmath>
#include <sstream>
#include <pango/pangocairo.h>

// ============================================================================
// Construction
// ============================================================================

PresetPicker::PresetPicker() {
  DLOG("PresetPicker::PresetPicker()");
  setVisible(false);
  setName("presets");
  refreshPresets();
}

// ============================================================================
// Thread-safe preset access
// ============================================================================

void PresetPicker::setPresets(const std::vector<std::string>& presets) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_presets = presets;
  m_isFetching = false;
}

std::vector<std::string> PresetPicker::getPresets() const {
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_presets;
}

// ============================================================================
// Preset fetching via SocketManager
// ============================================================================

void PresetPicker::refreshPresets() {
  if (m_isFetching) return;
  m_isFetching = true;

  DLOG("PresetPicker::refreshPresets() - using SocketManager");

  SocketManager::get().getEasyEffectsPresets([this](SocketManager::EasyEffectsData data) {
    DLOG("PresetPicker: got " + std::to_string(data.outputPresets.size()) + " presets");

    std::vector<std::string> presets = data.outputPresets;
    if (presets.empty()) {
      presets.push_back("(No presets)");
    }

    setPresets(presets);
    buildUI();

    // Request redraw
    if (g_pUIManager) {
      g_pUIManager->damageUI();
    }
  });
}

// ============================================================================
// UI Building
// ============================================================================

void PresetPicker::buildUI() {
  auto presets = getPresets();
  bool loading = presets.empty() || m_isFetching;
  if (loading) {
    presets = {"Loading..."};
  }

  float radius = 80.0f;
  float cubeSize = 70.0f;
  std::vector<std::shared_ptr<Element>> newChildren;

  for (size_t i = 0; i < presets.size(); ++i) {
    float angle = (i * 2.0 * M_PI / presets.size()) - M_PI / 2.0;
    float x = m_center.x + radius * std::cos(angle) - (cubeSize / 2.0);
    float y = m_center.y + radius * std::sin(angle) - (cubeSize / 2.0);

    const auto& preset = presets[i];
    auto btn = std::make_shared<Button>(
      Vector2D{x, y},
      Vector2D{cubeSize, cubeSize},
      CHyprColor{0, 0, 0, 0},
      preset,
      [this, preset]() {
        if (preset == "Loading..." || preset == "(No presets)") return;
        std::string cmd = "exec easyeffects -l \"" + preset + "\"";
        HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
        setVisible(false);
        if (g_pUIManager) g_pUIManager->damageUI();
      },
      0.0f
    );

    btn->setIcons("/home/snawy/.icons/ui_button.png",
                  "/home/snawy/.icons/ui_button_active.png");
    newChildren.push_back(btn);
  }

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_children = newChildren;
  }

  m_pos = {m_center.x - 500, m_center.y - 500};
  m_size = {1000, 1000};
}

// ============================================================================
// Toggle & Refresh
// ============================================================================

void PresetPicker::toggle() {
  setVisible(!isVisible());

  if (isVisible()) {
    Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
    PHLMONITOR mon = g_pCompositor->getMonitorFromVector(mousePos);
    if (!mon && !g_pCompositor->m_monitors.empty()) {
      mon = g_pCompositor->m_monitors[0];
    }

    setMonitor(mon);
    if (mon) {
      m_center = {
        static_cast<float>(mousePos.x - mon->m_position.x),
        static_cast<float>(mousePos.y - mon->m_position.y)
      };
    } else {
      m_center = {960.0f, 540.0f};
    }

    // Re-fetch presets if we don't have any
    auto presets = getPresets();
    if (presets.empty() || (presets.size() == 1 && presets[0] == "(No presets)")) {
      refreshPresets();
    } else {
      buildUI();
    }
  }

  if (g_pUIManager) g_pUIManager->damageUI();
}

void PresetPicker::refresh() {
  buildUI();
}

// ============================================================================
// Drawing
// ============================================================================

void PresetPicker::draw(cairo_t* cr) {
  if (!isVisible()) return;

  // Get children copy for thread safety
  std::vector<std::shared_ptr<Element>> children;
  std::vector<std::string> presets;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    children = m_children;
    presets = m_presets;
  }

  Theme& theme = Theme::get();
  float baseRadius = 80.0f;
  float innerRadius = 35.0f;

  // Get mouse position for intensity calculation
  Vector2D mousePos = g_pInputManager->getMouseCoordsInternal();
  auto mon = getMonitor();
  if (mon) {
    mousePos.x -= mon->m_position.x;
    mousePos.y -= mon->m_position.y;
  }
  Vector2D delta = {mousePos.x - m_center.x, mousePos.y - m_center.y};
  float mouseDist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
  float mouseAngle = std::atan2(delta.y, delta.x);
  float intensity = std::clamp((mouseDist - innerRadius) / (baseRadius - innerRadius), 0.0f, 1.2f);

  // Draw connectors from center to items
  for (size_t i = 0; i < children.size(); ++i) {
    if (!children[i]) continue;
    Vector2D btnPos = children[i]->getPos();
    Vector2D btnSize = children[i]->getSize();
    Vector2D btnCenter = {btnPos.x + btnSize.x / 2.0f, btnPos.y + btnSize.y / 2.0f};
    
    float btnAngle = std::atan2(btnCenter.y - m_center.y, btnCenter.x - m_center.x);
    float angleDiff = mouseAngle - btnAngle;
    while (angleDiff > M_PI) angleDiff -= 2.0f * M_PI;
    while (angleDiff < -M_PI) angleDiff += 2.0f * M_PI;
    
    float proximity = 1.0f - (std::abs(angleDiff) / (M_PI / 2.0f));
    proximity = std::clamp(proximity, 0.0f, 1.0f);
    float weight = 1.0f + proximity * intensity * 4.0f;
    float alpha = 0.15f + proximity * intensity * 0.45f;
    
    cairo_set_source_rgba(cr, theme.primary.r, theme.primary.g, theme.primary.b, alpha);
    cairo_set_line_width(cr, weight);
    cairo_move_to(cr, m_center.x, m_center.y);
    cairo_line_to(cr, btnCenter.x, btnCenter.y);
    cairo_stroke(cr);
  }

  // Draw outer circle guide
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.1);
  cairo_set_line_width(cr, 1.0);
  cairo_arc(cr, m_center.x, m_center.y, baseRadius, 0, 2.0 * M_PI);
  cairo_stroke(cr);

  // Draw center gradient
  float gradientGrow = intensity * 40.0f;
  float currentRadius = innerRadius + gradientGrow;
  cairo_pattern_t* pat = cairo_pattern_create_radial(
    m_center.x, m_center.y, 0,
    m_center.x, m_center.y, currentRadius);
  cairo_pattern_add_color_stop_rgba(pat, 0.0, theme.primary.r, theme.primary.g * 0.8f,
                                    theme.primary.b * 0.4f, 0.4 + intensity * 0.3);
  cairo_pattern_add_color_stop_rgba(pat, 0.4, theme.primary.r, theme.primary.g * 0.4f,
                                    0.0, 0.2 + intensity * 0.2);
  cairo_pattern_add_color_stop_rgba(pat, 1.0, 0.3, 0.0, 0.0, 0.0);
  cairo_set_source(cr, pat);
  cairo_arc(cr, m_center.x, m_center.y, currentRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);
  cairo_pattern_destroy(pat);

  // Draw inner circle
  cairo_set_source_rgba(cr, 0.15, 0.05, 0.05, 0.95);
  cairo_arc(cr, m_center.x, m_center.y, innerRadius, 0, 2.0 * M_PI);
  cairo_fill(cr);

  // Draw inner outline
  cairo_set_source_rgba(cr, theme.primary.r, theme.primary.g,
                        theme.primary.b, 0.3 + intensity * 0.4);
  cairo_set_line_width(cr, 1.0);
  cairo_arc(cr, m_center.x, m_center.y, innerRadius, 0, 2.0 * M_PI);
  cairo_stroke(cr);

  // Draw children (buttons)
  for (auto& child : children) {
    if (child && child->isVisible()) {
      cairo_save(cr);
      child->draw(cr);
      cairo_restore(cr);
    }
  }
}

// ============================================================================
// Mouse Events
// ============================================================================

bool PresetPicker::onMouseDown(const Vector2D& pos) {
  std::vector<std::shared_ptr<Element>> children;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    children = m_children;
  }

  for (auto& child : children) {
    if (child && child->contains(pos)) {
      return child->onMouseDown(pos);
    }
  }
  return false;
}

bool PresetPicker::onMouseUp(const Vector2D& pos) {
  std::vector<std::shared_ptr<Element>> children;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    children = m_children;
  }

  for (auto& child : children) {
    if (child && child->contains(pos)) {
      return child->onMouseUp(pos);
    }
  }
  return false;
}

void PresetPicker::onMouseEnter() {
  m_hovered = true;
}

void PresetPicker::onMouseLeave() {
  m_hovered = false;
  std::vector<std::shared_ptr<Element>> children;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    children = m_children;
  }
  for (auto& child : children) {
    if (child && child->isHovered()) {
      child->onMouseLeave();
    }
  }
}

void PresetPicker::onMouseMove(const Vector2D& pos) {
  // Get data copies under lock
  std::vector<std::shared_ptr<Element>> children;
  std::vector<std::string> presets;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    children = m_children;
    presets = m_presets;
  }

  if (children.empty()) return;

  Vector2D delta = {pos.x - m_center.x, pos.y - m_center.y};
  float mouseDist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
  float mouseAngle = std::atan2(delta.y, delta.x);

  float baseRadius = 80.0f;
  float innerRadius = 35.0f;
  float triggerRadius = 160.0f;

  // Update button positions
  float maxShorten = 0.5f;
  float intensity = std::clamp(
    (mouseDist - innerRadius) / (baseRadius - innerRadius), 0.0f, 1.0f);
  float cubeSize = 70.0f;

  int closestIdx = -1;
  if (!presets.empty()) {
    float relAngle = mouseAngle + static_cast<float>(M_PI) / 2.0f;
    while (relAngle < 0) relAngle += 2.0f * static_cast<float>(M_PI);
    while (relAngle > 2.0f * static_cast<float>(M_PI)) {
      relAngle -= 2.0f * static_cast<float>(M_PI);
    }
    int n = static_cast<int>(presets.size());
    float step = (2.0f * static_cast<float>(M_PI)) / static_cast<float>(n);
    closestIdx = static_cast<int>(std::round(relAngle / step)) % n;
  }

  for (size_t i = 0; i < children.size(); ++i) {
    auto& child = children[i];
    if (!child) continue;

    float baseAngle = (static_cast<float>(i) * 2.0f * static_cast<float>(M_PI) /
                       static_cast<float>(children.size())) -
                      static_cast<float>(M_PI) / 2.0f;

    float angleDiff = mouseAngle - baseAngle;
    while (angleDiff > static_cast<float>(M_PI)) {
      angleDiff -= 2.0f * static_cast<float>(M_PI);
    }
    while (angleDiff < -static_cast<float>(M_PI)) {
      angleDiff += 2.0f * static_cast<float>(M_PI);
    }

    float normDiff = std::abs(angleDiff) / static_cast<float>(M_PI);
    float currentRadius = baseRadius * (1.0f - normDiff * maxShorten * intensity);

    Vector2D newPos = {
      m_center.x + currentRadius * std::cos(baseAngle) - cubeSize / 2.0f,
      m_center.y + currentRadius * std::sin(baseAngle) - cubeSize / 2.0f
    };
    child->setPos(newPos);

    // Active state logic
    bool isClosest = (static_cast<int>(i) == closestIdx) && (mouseDist > innerRadius);
    bool isDirectHover = child->contains(pos);
    bool shouldBeActive = isClosest || isDirectHover;

    if (shouldBeActive && !child->isHovered()) {
        child->onMouseEnter();
    } else if (!shouldBeActive && child->isHovered()) {
        child->onMouseLeave();
    }
  }

  // Check for trigger on fling distance
  if (mouseDist > triggerRadius && closestIdx >= 0 && closestIdx < static_cast<int>(presets.size())) {
    const auto& preset = presets[closestIdx];
    if (preset != "Loading..." && preset != "(No presets)") {
      std::string cmd = "exec easyeffects -l \"" + preset + "\"";
      HyprlandAPI::invokeHyprctlCommand("dispatch", cmd);
      setVisible(false);
    }
  }

  if (g_pUIManager) g_pUIManager->damageUI();
}

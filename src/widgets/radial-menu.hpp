#pragma once

#include "element.hpp"
#include "../core/theme.hpp"
#include <vector>
#include <memory>
#include <functional>
#include <string>

/**
 * Reusable radial menu component.
 * Items arranged in a circle around a center point.
 */
class RadialMenu : public Element {
 public:
  struct Item {
    std::string label;
    std::string iconPath;
    std::string activeIconPath;
    std::function<void()> callback;
  };

  RadialMenu();
  ~RadialMenu() override = default;

  void draw(cairo_t* cr) override;
  bool onMouseDown(const Vector2D& pos) override;
  bool onMouseUp(const Vector2D& pos) override;
  void onMouseMove(const Vector2D& pos) override;
  void onMouseEnter() override;
  void onMouseLeave() override;

  // Configuration
  void setCenter(const Vector2D& center) { m_center = center; }
  Vector2D getCenter() const { return m_center; }
  void setRadius(float radius) { m_radius = radius; }
  void setInnerRadius(float radius) { m_innerRadius = radius; }
  void setTriggerRadius(float radius) { m_triggerRadius = radius; }

  // Items
  void setItems(const std::vector<Item>& items);
  void clearItems();
  int getItemCount() const { return static_cast<int>(m_items.size()); }

  // Visual options
  void setShowConnectors(bool show) { m_showConnectors = show; }
  void setShowTether(bool show) { m_showTether = show; }
  void setShowGradient(bool show) { m_showGradient = show; }
  void setItemSize(float size) { m_itemSize = size; }

  // Get which item mouse is closest to (-1 if none)
  int getHoveredIndex() const { return m_hoveredIndex; }

 protected:
  void drawConnectors(cairo_t* cr, float mouseAngle, float intensity);
  void drawCenterGradient(cairo_t* cr, float intensity);
  void drawTether(cairo_t* cr, const Vector2D& mouseLocal);
  void drawItems(cairo_t* cr);
  int calculateClosestItem(const Vector2D& mouseLocal);

  Vector2D m_center{0, 0};
  float m_radius = 100.0f;
  float m_innerRadius = 35.0f;
  float m_triggerRadius = 160.0f;
  float m_itemSize = 70.0f;

  std::vector<Item> m_items;
  std::vector<std::shared_ptr<Element>> m_itemButtons;
  int m_hoveredIndex = -1;

  bool m_showConnectors = true;
  bool m_showTether = true;
  bool m_showGradient = true;

  Vector2D m_lastMousePos{0, 0};
};

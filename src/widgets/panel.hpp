#pragma once

#include "element.hpp"
#include "../core/layout.hpp"
#include "../core/theme.hpp"
#include <vector>
#include <memory>

/**
 * Container widget with background and automatic layout.
 * Can contain child elements arranged via Layout system.
 */
class Panel : public Element {
 public:
  Panel(LayoutType layoutType = LayoutType::Vertical);
  ~Panel() override = default;

  void draw(cairo_t* cr) override;
  bool onMouseDown(const Vector2D& pos) override;
  bool onMouseUp(const Vector2D& pos) override;
  void onMouseMove(const Vector2D& pos) override;
  void onMouseEnter() override;
  void onMouseLeave() override;

  // Child management
  void addChild(std::shared_ptr<Element> child);
  void removeChild(std::shared_ptr<Element> child);
  void clearChildren();
  const std::vector<std::shared_ptr<Element>>& getChildren() const {
    return m_children;
  }

  // Layout configuration
  void setLayout(LayoutType type) { m_layout.type = type; }
  void setGap(float gap) { m_layout.gap = gap; }
  void setPadding(float padding) { m_layout.padding = padding; }
  void setAlign(Align main, Align cross = Align::Center) {
    m_layout.mainAlign = main;
    m_layout.crossAlign = cross;
  }

  // Appearance
  void setBackgroundColor(const CHyprColor& color) { m_backgroundColor = color; }
  void setBorderRadius(float radius) { m_borderRadius = radius; }
  void setShowBackground(bool show) { m_showBackground = show; }

  // Re-arrange children based on layout
  void arrangeChildren();

 protected:
  std::vector<std::shared_ptr<Element>> m_children;
  Layout m_layout;
  CHyprColor m_backgroundColor;
  float m_borderRadius;
  bool m_showBackground = true;
};

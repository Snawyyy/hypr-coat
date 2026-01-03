#include "panel.hpp"
#include <algorithm>
#include <cmath>

Panel::Panel(LayoutType layoutType) {
  m_layout.type = layoutType;
  m_backgroundColor = Theme::get().background;
  m_borderRadius = Theme::get().borderRadius;
  m_layout.padding = Theme::get().padding;
  m_layout.gap = Theme::get().margin;
}

void Panel::addChild(std::shared_ptr<Element> child) {
  if (child) {
    m_children.push_back(child);
    arrangeChildren();
  }
}

void Panel::removeChild(std::shared_ptr<Element> child) {
  m_children.erase(
    std::remove(m_children.begin(), m_children.end(), child),
    m_children.end());
  arrangeChildren();
}

void Panel::clearChildren() {
  m_children.clear();
}

void Panel::arrangeChildren() {
  m_layout.arrange(m_children, m_pos, m_size);
}

void Panel::draw(cairo_t* cr) {
  if (m_showBackground) {
    // Draw rounded rectangle background
    float x = m_pos.x;
    float y = m_pos.y;
    float w = m_size.x;
    float h = m_size.y;
    float r = std::min(m_borderRadius, std::min(w / 2.0f, h / 2.0f));

    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);

    cairo_set_source_rgba(cr, m_backgroundColor.r, m_backgroundColor.g,
                          m_backgroundColor.b, m_backgroundColor.a);
    cairo_fill(cr);
  }

  // Draw children
  for (auto& child : m_children) {
    if (child && child->isVisible()) {
      child->draw(cr);
    }
  }
}

bool Panel::onMouseDown(const Vector2D& pos) {
  if (!contains(pos)) return false;
  
  for (auto& child : m_children) {
    if (child && child->isVisible() && child->contains(pos)) {
      if (child->onMouseDown(pos)) return true;
    }
  }
  return false;
}

bool Panel::onMouseUp(const Vector2D& pos) {
  for (auto& child : m_children) {
    if (child && child->isVisible() && child->contains(pos)) {
      if (child->onMouseUp(pos)) return true;
    }
  }
  return false;
}

void Panel::onMouseMove(const Vector2D& pos) {
  for (auto& child : m_children) {
    if (!child || !child->isVisible()) continue;
    
    bool wasHovered = child->isHovered();
    bool isInside = child->contains(pos);
    
    if (isInside && !wasHovered) {
      child->onMouseEnter();
    } else if (!isInside && wasHovered) {
      child->onMouseLeave();
    }
    
    if (isInside) {
      child->onMouseMove(pos);
    }
  }
}

void Panel::onMouseEnter() {
  m_hovered = true;
}

void Panel::onMouseLeave() {
  m_hovered = false;
  for (auto& child : m_children) {
    if (child && child->isHovered()) {
      child->onMouseLeave();
    }
  }
}

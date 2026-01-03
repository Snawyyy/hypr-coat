#include "layout.hpp"
#include "../widgets/element.hpp"
#include <cmath>

void Layout::arrange(std::vector<std::shared_ptr<Element>>& children,
                     const Vector2D& containerPos,
                     const Vector2D& containerSize) {
  if (children.empty()) return;

  switch (type) {
    case LayoutType::Horizontal:
      arrangeHorizontal(children, containerPos, containerSize);
      break;
    case LayoutType::Vertical:
      arrangeVertical(children, containerPos, containerSize);
      break;
    case LayoutType::Radial: {
      Vector2D center = {
        containerPos.x + containerSize.x / 2.0f,
        containerPos.y + containerSize.y / 2.0f
      };
      float radius = std::min(containerSize.x, containerSize.y) / 2.0f - padding;
      arrangeRadial(children, center, radius);
      break;
    }
    case LayoutType::None:
    default:
      // Manual positioning - do nothing
      break;
  }
}

void Layout::arrangeHorizontal(std::vector<std::shared_ptr<Element>>& children,
                               const Vector2D& pos, const Vector2D& size) {
  float totalChildWidth = 0.0f;
  for (auto& child : children) {
    if (child) totalChildWidth += child->getSize().x;
  }
  
  float totalGaps = gap * static_cast<float>(children.size() - 1);
  float availableWidth = size.x - padding * 2.0f;
  float startX = pos.x + padding;
  
  // Calculate starting position based on alignment
  if (mainAlign == Align::Center) {
    startX = pos.x + (size.x - totalChildWidth - totalGaps) / 2.0f;
  } else if (mainAlign == Align::End) {
    startX = pos.x + size.x - padding - totalChildWidth - totalGaps;
  } else if (mainAlign == Align::SpaceBetween && children.size() > 1) {
    float spacing = (availableWidth - totalChildWidth) / 
                    static_cast<float>(children.size() - 1);
    float x = pos.x + padding;
    for (auto& child : children) {
      if (!child) continue;
      float y = pos.y + padding;
      if (crossAlign == Align::Center) {
        y = pos.y + (size.y - child->getSize().y) / 2.0f;
      } else if (crossAlign == Align::End) {
        y = pos.y + size.y - padding - child->getSize().y;
      }
      child->setPos({x, y});
      x += child->getSize().x + spacing;
    }
    return;
  }

  float x = startX;
  for (auto& child : children) {
    if (!child) continue;
    float y = pos.y + padding;
    if (crossAlign == Align::Center) {
      y = pos.y + (size.y - child->getSize().y) / 2.0f;
    } else if (crossAlign == Align::End) {
      y = pos.y + size.y - padding - child->getSize().y;
    }
    child->setPos({x, y});
    x += child->getSize().x + gap;
  }
}

void Layout::arrangeVertical(std::vector<std::shared_ptr<Element>>& children,
                             const Vector2D& pos, const Vector2D& size) {
  float totalChildHeight = 0.0f;
  for (auto& child : children) {
    if (child) totalChildHeight += child->getSize().y;
  }
  
  float totalGaps = gap * static_cast<float>(children.size() - 1);
  float availableHeight = size.y - padding * 2.0f;
  float startY = pos.y + padding;
  
  if (mainAlign == Align::Center) {
    startY = pos.y + (size.y - totalChildHeight - totalGaps) / 2.0f;
  } else if (mainAlign == Align::End) {
    startY = pos.y + size.y - padding - totalChildHeight - totalGaps;
  } else if (mainAlign == Align::SpaceBetween && children.size() > 1) {
    float spacing = (availableHeight - totalChildHeight) / 
                    static_cast<float>(children.size() - 1);
    float y = pos.y + padding;
    for (auto& child : children) {
      if (!child) continue;
      float x = pos.x + padding;
      if (crossAlign == Align::Center) {
        x = pos.x + (size.x - child->getSize().x) / 2.0f;
      } else if (crossAlign == Align::End) {
        x = pos.x + size.x - padding - child->getSize().x;
      }
      child->setPos({x, y});
      y += child->getSize().y + spacing;
    }
    return;
  }

  float y = startY;
  for (auto& child : children) {
    if (!child) continue;
    float x = pos.x + padding;
    if (crossAlign == Align::Center) {
      x = pos.x + (size.x - child->getSize().x) / 2.0f;
    } else if (crossAlign == Align::End) {
      x = pos.x + size.x - padding - child->getSize().x;
    }
    child->setPos({x, y});
    y += child->getSize().y + gap;
  }
}

void Layout::arrangeRadial(std::vector<std::shared_ptr<Element>>& children,
                           const Vector2D& center, float radius) {
  size_t n = children.size();
  if (n == 0) return;
  
  for (size_t i = 0; i < n; ++i) {
    if (!children[i]) continue;
    
    float angle = (static_cast<float>(i) * 2.0f * static_cast<float>(M_PI) / 
                   static_cast<float>(n)) - static_cast<float>(M_PI) / 2.0f;
    
    Vector2D childSize = children[i]->getSize();
    float x = center.x + radius * std::cos(angle) - childSize.x / 2.0f;
    float y = center.y + radius * std::sin(angle) - childSize.y / 2.0f;
    
    children[i]->setPos({x, y});
  }
}

#pragma once

#include <hyprland/src/includes.hpp>
#include <vector>
#include <memory>

class Element;  // Forward declaration

/**
 * Layout types for automatic widget positioning.
 */
enum class LayoutType {
  None,        // Manual positioning
  Horizontal,  // Left to right
  Vertical,    // Top to bottom
  Radial       // Circular arrangement
};

/**
 * Alignment options for layout children.
 */
enum class Align {
  Start,
  Center,
  End,
  SpaceBetween,
  SpaceAround
};

/**
 * Layout configuration and calculation.
 */
class Layout {
 public:
  LayoutType type = LayoutType::None;
  Align mainAlign = Align::Start;
  Align crossAlign = Align::Center;
  float gap = 8.0f;
  float padding = 0.0f;

  /**
   * Arrange children within container bounds.
   * Updates each child's position based on layout rules.
   */
  void arrange(std::vector<std::shared_ptr<Element>>& children,
               const Vector2D& containerPos,
               const Vector2D& containerSize);

 private:
  void arrangeHorizontal(std::vector<std::shared_ptr<Element>>& children,
                         const Vector2D& pos, const Vector2D& size);
  void arrangeVertical(std::vector<std::shared_ptr<Element>>& children,
                       const Vector2D& pos, const Vector2D& size);
  void arrangeRadial(std::vector<std::shared_ptr<Element>>& children,
                     const Vector2D& center, float radius);
};
